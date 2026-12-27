/* layout.c - the same particle update with three data layouts, and a list versus an array.
 * The update reads x and vx and writes x: 16 bytes of useful data per particle. */
#include <string.h>
#include "bench.h"

#define N (2 << 20)                               /* 2M particles */

/* 1. Array of structures: everything about a particle together (128 bytes). */
struct particle {
    double x, y, z, vx, vy, vz, mass, charge;     /* 64 bytes of physics */
    char   name[48];                              /* cold data, rarely used */
    long   id, flags;
};
/* 2. Hot/cold split: physics in one array, everything else in another. */
struct hot { double x, y, z, vx, vy, vz, mass, charge; };   /* 64 bytes */
struct cold { char name[48]; long id, flags; };
/* 3. Structure of arrays: one array per field. */
struct soa { double *x, *y, *z, *vx, *vy, *vz, *mass, *charge; };

static struct particle *aos;
static struct hot *hot;
static struct soa soa;
static const double dt = 0.001;

static void step_aos(void *a) { (void)a; for (long i = 0; i < N; i++) aos[i].x += aos[i].vx * dt; }
static void step_hot(void *a) { (void)a; for (long i = 0; i < N; i++) hot[i].x += hot[i].vx * dt; }
static void step_soa(void *a) { (void)a; for (long i = 0; i < N; i++) soa.x[i] += soa.vx[i] * dt; }

/* Linked list versus array of the same values. */
struct node { struct node *next; double v; };
static struct node *head_seq, *head_rand;
static double *arr;
static volatile double sink;

static void sum_list(void *h) { double s = 0; for (struct node *p = h; p; p = p->next) s += p->v; sink = s; }
static void sum_arr(void *a) { (void)a; double s = 0; for (long i = 0; i < N; i++) s += arr[i]; sink = s; }

static struct node *build_list(struct node *pool, int shuffled)
{
    long *order = malloc(N * sizeof *order);
    for (long i = 0; i < N; i++) order[i] = i;
    if (shuffled)
        for (long i = N - 1; i > 0; i--) {
            long j = ((long)rand() << 16 ^ rand()) % (i + 1), t = order[i];
            order[i] = order[j]; order[j] = t;
        }
    for (long i = 0; i < N; i++) {
        pool[order[i]].v = 1.0;
        pool[order[i]].next = i + 1 < N ? &pool[order[i + 1]] : NULL;
    }
    struct node *h = &pool[order[0]];
    free(order);
    return h;
}

int main(void)
{
    aos = calloc(N, sizeof *aos);
    hot = calloc(N, sizeof *hot);
    double **f[] = { &soa.x, &soa.y, &soa.z, &soa.vx, &soa.vy, &soa.vz, &soa.mass, &soa.charge };
    for (int k = 0; k < 8; k++) *f[k] = calloc(N, sizeof(double));
    for (long i = 0; i < N; i++) aos[i].vx = hot[i].vx = soa.vx[i] = 1.0;

    double tpns = tsc_per_ns();
    printf("sizeof(struct particle) = %zu, sizeof(struct hot) = %zu\n\n", sizeof(struct particle), sizeof(struct hot));
    printf("%-32s %10s %14s\n", "particle update (x += vx*dt)", "ns/item", "MB touched");
    struct { const char *name; void (*fn)(void *); double mb; } v[] = {
        { "array of structures (128 B)", step_aos, N * 128.0 / (1 << 20) },
        { "hot/cold split (64 B hot)",   step_hot, N * 64.0 / (1 << 20) },
        { "structure of arrays",         step_soa, N * 16.0 / (1 << 20) } };
    for (int k = 0; k < 3; k++)
        printf("%-32s %10.2f %14.0f\n", v[k].name, measure(v[k].fn, NULL, 5, NULL) / tpns / N, v[k].mb);

    srand(1);
    struct node *pool1 = malloc(N * sizeof *pool1), *pool2 = malloc(N * sizeof *pool2);
    head_seq = build_list(pool1, 0);
    head_rand = build_list(pool2, 1);
    arr = malloc(N * sizeof *arr);
    for (long i = 0; i < N; i++) arr[i] = 1.0;
    printf("\n%-32s %10s\n", "summing 2M values", "ns/item");
    printf("%-32s %10.2f\n", "array", measure(sum_arr, NULL, 5, NULL) / tpns / N);
    printf("%-32s %10.2f\n", "linked list, nodes in order", measure(sum_list, head_seq, 5, NULL) / tpns / N);
    printf("%-32s %10.2f\n", "linked list, nodes shuffled", measure(sum_list, head_rand, 5, NULL) / tpns / N);
    return 0;
}
