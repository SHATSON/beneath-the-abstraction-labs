/* ycsb.c - YCSB core workloads A, B, C and E against SQLite, LMDB and RocksDB, in one program.
 * The request generator follows YCSB's CoreWorkload: keys "user" + a hashed record number,
 * popularity drawn from a scrambled Zipfian distribution (constant 0.99), 1000-byte values,
 * scans of 1-100 records, inserts appending new record numbers.
 * Build: gcc -O2 -Wall -o ycsb ycsb.c -lsqlite3 -llmdb -lrocksdb -lm
 * Usage: ycsb ENGINE DIR RECORDS OPS SYNC(0|1) */
#include <lmdb.h>
#include <math.h>
#include <rocksdb/c.h>
#include <sqlite3.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define VLEN 1000
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static uint64_t rng = 88172645463325252ULL;
static uint64_t xr(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }
static double uni(void) { return (xr() >> 11) * (1.0 / 9007199254740992.0); }

/* ---- Zipfian generator (Gray et al., "Quickly generating billion-record synthetic databases"), as in YCSB */
static double zeta(uint64_t n, double theta) { double s = 0; for (uint64_t i = 1; i <= n; i++) s += 1 / pow(i, theta); return s; }
static struct { uint64_t n; double theta, alpha, zetan, eta, zeta2; } Z;
static void zipf_init(uint64_t n) {
    Z.n = n; Z.theta = 0.99; Z.zeta2 = zeta(2, Z.theta); Z.zetan = zeta(n, Z.theta);
    Z.alpha = 1 / (1 - Z.theta); Z.eta = (1 - pow(2.0 / n, 1 - Z.theta)) / (1 - Z.zeta2 / Z.zetan);
}
static uint64_t zipf(void) {                 /* 0 is the most popular item */
    double u = uni(), uz = u * Z.zetan;
    if (uz < 1) return 0;
    if (uz < 1 + pow(0.5, Z.theta)) return 1;
    return (uint64_t)(Z.n * pow(Z.eta * u - Z.eta + 1, Z.alpha));
}
static uint64_t fnv(uint64_t v) {            /* FNV-1a over the 8 bytes, YCSB's key scrambler */
    uint64_t h = 0xCBF29CE484222325ULL;
    for (int i = 0; i < 8; i++) { h ^= v & 0xff; h *= 1099511628211ULL; v >>= 8; }
    return h;
}
static int key(char *k, uint64_t recno) { return sprintf(k, "user%019llu", (unsigned long long)fnv(recno)); }
static char pool[1 << 16], *val = pool;     /* values: 1000 random letters from a 64 KiB pool */
static void fill(void) { for (int i = 0; i < (int)sizeof pool; i++) pool[i] = 'a' + xr() % 26; }
static void next_value(void) { val = pool + xr() % (sizeof pool - VLEN); }

/* ---- one interface, three engines */
typedef struct {
    void (*put)(const char *k, int kl);
    int (*get)(const char *k, int kl);
    int (*scan)(const char *k, int kl, int n);
    void (*close)(void);
} Engine;
static int SYNC;

static sqlite3 *S; static sqlite3_stmt *s_put, *s_get, *s_scan;
static void sq_put(const char *k, int kl) {
    next_value();
    sqlite3_bind_text(s_put, 1, k, kl, SQLITE_STATIC); sqlite3_bind_blob(s_put, 2, val, VLEN, SQLITE_STATIC);
    if (sqlite3_step(s_put) != SQLITE_DONE) { fprintf(stderr, "%s\n", sqlite3_errmsg(S)); exit(1); }
    sqlite3_reset(s_put);
}
static int sq_get(const char *k, int kl) {
    sqlite3_bind_text(s_get, 1, k, kl, SQLITE_STATIC);
    int r = sqlite3_step(s_get) == SQLITE_ROW ? sqlite3_column_bytes(s_get, 0) : -1; sqlite3_reset(s_get); return r;
}
static int sq_scan(const char *k, int kl, int n) {
    sqlite3_bind_text(s_scan, 1, k, kl, SQLITE_STATIC); sqlite3_bind_int(s_scan, 2, n);
    int c = 0; while (sqlite3_step(s_scan) == SQLITE_ROW) c += sqlite3_column_bytes(s_scan, 1) > 0;
    sqlite3_reset(s_scan); return c;
}
static void sq_close(void) { sqlite3_finalize(s_put); sqlite3_finalize(s_get); sqlite3_finalize(s_scan); sqlite3_close(S); }
static Engine sq_open(const char *dir) {
    char p[512]; snprintf(p, sizeof p, "%s/ycsb.sqlite", dir);
    sqlite3_open(p, &S);
    if (getenv("PAGE_SIZE")) { char q[64]; snprintf(q, sizeof q, "PRAGMA page_size=%s", getenv("PAGE_SIZE")); sqlite3_exec(S, q, 0, 0, 0); }
    sqlite3_exec(S, "PRAGMA journal_mode=WAL; CREATE TABLE IF NOT EXISTS kv(k TEXT PRIMARY KEY, v BLOB) WITHOUT ROWID;", 0, 0, 0);
    sqlite3_exec(S, SYNC ? "PRAGMA synchronous=FULL" : "PRAGMA synchronous=OFF", 0, 0, 0);
    sqlite3_prepare_v2(S, "INSERT OR REPLACE INTO kv VALUES(?, ?)", -1, &s_put, 0);
    sqlite3_prepare_v2(S, "SELECT v FROM kv WHERE k = ?", -1, &s_get, 0);
    sqlite3_prepare_v2(S, "SELECT k, v FROM kv WHERE k >= ? ORDER BY k LIMIT ?", -1, &s_scan, 0);
    return (Engine){sq_put, sq_get, sq_scan, sq_close};
}

static MDB_env *L; static MDB_dbi Ldbi;
static void lm_put(const char *k, int kl) {
    next_value();
    MDB_txn *t; MDB_val K = {kl, (void *)k}, V = {VLEN, val};
    mdb_txn_begin(L, 0, 0, &t);
    int rc = mdb_put(t, Ldbi, &K, &V, 0); if (rc) { fprintf(stderr, "mdb_put: %s\n", mdb_strerror(rc)); exit(1); }
    mdb_txn_commit(t);
}
static int lm_get(const char *k, int kl) {
    MDB_txn *t; MDB_val K = {kl, (void *)k}, V; mdb_txn_begin(L, 0, MDB_RDONLY, &t);
    int r = mdb_get(t, Ldbi, &K, &V) == 0 ? (int)V.mv_size : -1; mdb_txn_abort(t); return r;
}
static int lm_scan(const char *k, int kl, int n) {
    MDB_txn *t; MDB_cursor *c; MDB_val K = {kl, (void *)k}, V; int got = 0;
    mdb_txn_begin(L, 0, MDB_RDONLY, &t); mdb_cursor_open(t, Ldbi, &c);
    for (int rc = mdb_cursor_get(c, &K, &V, MDB_SET_RANGE); rc == 0 && got < n; rc = mdb_cursor_get(c, &K, &V, MDB_NEXT))
        got += ((char *)V.mv_data)[0] != 0;
    mdb_cursor_close(c); mdb_txn_abort(t); return got;
}
static void lm_close(void) { mdb_env_close(L); }
static Engine lm_open(const char *dir) {
    MDB_txn *t; mdb_env_create(&L); mdb_env_set_mapsize(L, 8ULL << 30);
    int rc = mdb_env_open(L, dir, SYNC ? 0 : MDB_NOSYNC, 0644); if (rc) { fprintf(stderr, "%s\n", mdb_strerror(rc)); exit(1); }
    mdb_txn_begin(L, 0, 0, &t); mdb_dbi_open(t, 0, 0, &Ldbi); mdb_txn_commit(t);
    return (Engine){lm_put, lm_get, lm_scan, lm_close};
}

static rocksdb_t *R; static rocksdb_writeoptions_t *Rw; static rocksdb_readoptions_t *Rr; static rocksdb_options_t *Ro;
static void rk_put(const char *k, int kl) {
    next_value();
    char *err = 0; rocksdb_put(R, Rw, k, kl, val, VLEN, &err); if (err) { fprintf(stderr, "%s\n", err); exit(1); }
}
static int rk_get(const char *k, int kl) {
    char *err = 0; size_t vl; char *v = rocksdb_get(R, Rr, k, kl, &vl, &err);
    if (!v) return -1;
    free(v); return (int)vl;
}
static int rk_scan(const char *k, int kl, int n) {
    rocksdb_iterator_t *it = rocksdb_create_iterator(R, Rr); int got = 0; size_t vl;
    for (rocksdb_iter_seek(it, k, kl); rocksdb_iter_valid(it) && got < n; rocksdb_iter_next(it))
        got += rocksdb_iter_value(it, &vl)[0] != 0;
    rocksdb_iter_destroy(it); return got;
}
static void rk_close(void) { rocksdb_close(R); }
static Engine rk_open(const char *dir) {
    char *err = 0; Ro = rocksdb_options_create(); rocksdb_options_set_create_if_missing(Ro, 1);
    rocksdb_block_based_table_options_t *bb = rocksdb_block_based_options_create();
    rocksdb_block_based_options_set_block_cache(bb, rocksdb_cache_create_lru(64 << 20));
    rocksdb_block_based_options_set_filter_policy(bb, rocksdb_filterpolicy_create_bloom(10));
    rocksdb_options_set_block_based_table_factory(Ro, bb);
    R = rocksdb_open(Ro, dir, &err); if (err) { fprintf(stderr, "%s\n", err); exit(1); }
    Rw = rocksdb_writeoptions_create(); rocksdb_writeoptions_set_sync(Rw, SYNC); Rr = rocksdb_readoptions_create();
    return (Engine){rk_put, rk_get, rk_scan, rk_close};
}

int main(int argc, char **argv) {
    if (argc < 6) { fprintf(stderr, "usage: ycsb sqlite|lmdb|rocksdb DIR RECORDS OPS SYNC\n"); return 2; }
    const char *eng = argv[1], *dir = argv[2]; uint64_t n = atoll(argv[3]), ops = atoll(argv[4]); SYNC = atoi(argv[5]);
    Engine E = !strcmp(eng, "sqlite") ? sq_open(dir) : !strcmp(eng, "lmdb") ? lm_open(dir) : rk_open(dir);
    char k[64]; int kl; fill();
    double t = now();
    for (uint64_t i = 0; i < n; i++) { kl = key(k, i); E.put(k, kl); }   /* load phase */
    printf("%-8s sync=%d load %7.0f ops/s\n", eng, SYNC, n / (now() - t));
    zipf_init(n); uint64_t inserted = n;
    struct { char name; double read, update, scan, insert; } W[] = {
        {'A', .5, .5, 0, 0}, {'B', .95, .05, 0, 0}, {'C', 1, 0, 0, 0}, {'E', 0, 0, .95, .05}};
    for (int w = 0; w < 4; w++) {
        uint64_t miss = 0; t = now();
        for (uint64_t i = 0; i < ops; i++) {
            double r = uni(); uint64_t rec = zipf() % inserted;
            kl = key(k, rec);
            if (r < W[w].read) miss += E.get(k, kl) < 0;
            else if (r < W[w].read + W[w].update) E.put(k, kl);
            else if (r < W[w].read + W[w].update + W[w].scan) E.scan(k, kl, 1 + xr() % 100);
            else { kl = key(k, inserted++); E.put(k, kl); }
        }
        printf("%-8s sync=%d workload %c %7.0f ops/s%s\n", eng, SYNC, W[w].name, ops / (now() - t), miss ? " (MISSES!)" : "");
    }
    E.close(); return 0;
}
