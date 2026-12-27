/* host.c - a plugin host built on the Wasmtime C API. Each *.wasm in a directory is a plugin
 * that exports name(), alloc(n) and transform(in, n, out, cap), and may import env.host_log.
 * Every plugin runs in its own store, with a fuel budget, so a plugin that loops or crashes
 * costs only itself.
 * Build: gcc -O2 -Wall -Iinclude -o host host.c -Llib -lwasmtime -Wl,-rpath,'$ORIGIN/lib'
 * Usage: host PLUGIN_DIR "input text" */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <wasmtime.h>

#define FUEL 50000000ULL

static void fail(const char *what, wasmtime_error_t *err, wasm_trap_t *trap) {
    wasm_byte_vec_t msg;
    if (err) wasmtime_error_message(err, &msg); else wasm_trap_message(trap, &msg);
    size_t end = msg.size, start;                             /* print the last line: the cause */
    while (end && (msg.data[end - 1] == '\n' || msg.data[end - 1] == 0)) end--;
    for (start = end; start && msg.data[start - 1] != '\n'; start--) {}
    printf("  %s failed: %.*s\n", what, (int)(end - start), msg.data + start);
    wasm_byte_vec_delete(&msg);
    if (err) wasmtime_error_delete(err); else wasm_trap_delete(trap);
}

/* env.host_log(ptr, len): the only thing a plugin can ask of the host */
static wasm_trap_t *host_log(void *env, wasmtime_caller_t *caller, const wasmtime_val_t *args,
                             size_t nargs, wasmtime_val_t *results, size_t nresults) {
    (void)env; (void)nargs; (void)results; (void)nresults;
    wasmtime_extern_t mem;
    if (!wasmtime_caller_export_get(caller, "memory", 6, &mem)) return NULL;
    wasmtime_context_t *cx = wasmtime_caller_context(caller);
    uint8_t *base = wasmtime_memory_data(cx, &mem.of.memory);
    size_t size = wasmtime_memory_data_size(cx, &mem.of.memory);
    uint32_t p = args[0].of.i32, n = args[1].of.i32;
    if ((uint64_t)p + n > size) return wasmtime_trap_new("host_log: bad pointer", 21);  /* check! */
    printf("  [plugin log] %.*s\n", (int)n, base + p);
    return NULL;
}

static int call(wasmtime_context_t *cx, wasmtime_instance_t *inst, const char *fn,
                wasmtime_val_t *args, size_t nargs, wasmtime_val_t *res) {
    wasmtime_extern_t f; wasm_trap_t *trap = NULL;
    if (!wasmtime_instance_export_get(cx, inst, fn, strlen(fn), &f)) { printf("  no export %s\n", fn); return -1; }
    wasmtime_error_t *err = wasmtime_func_call(cx, &f.of.func, args, nargs, res, 1, &trap);
    if (err || trap) { fail(fn, err, trap); return -1; }
    return 0;
}

static void run_plugin(wasm_engine_t *engine, const char *path, const char *input) {
    FILE *fp = fopen(path, "rb"); fseek(fp, 0, SEEK_END); long len = ftell(fp); rewind(fp);
    wasm_byte_vec_t bin; wasm_byte_vec_new_uninitialized(&bin, len);
    if (fread(bin.data, 1, len, fp) != (size_t)len) { fclose(fp); return; }
    fclose(fp);
    printf("%s (%ld bytes)\n", path, len);
    struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    wasmtime_module_t *module; wasmtime_error_t *err = wasmtime_module_new(engine, (uint8_t *)bin.data, bin.size, &module);
    wasm_byte_vec_delete(&bin);
    if (err) { fail("compile", err, NULL); return; }
    wasmtime_store_t *store = wasmtime_store_new(engine, NULL, NULL);   /* one store per plugin */
    wasmtime_context_t *cx = wasmtime_store_context(store);
    wasmtime_context_set_fuel(cx, FUEL);
    wasmtime_linker_t *linker = wasmtime_linker_new(engine);
    wasm_functype_t *ty = wasm_functype_new_2_0(wasm_valtype_new_i32(), wasm_valtype_new_i32());
    wasmtime_linker_define_func(linker, "env", 3, "host_log", 8, ty, host_log, NULL, NULL);
    wasm_functype_delete(ty);
    wasmtime_instance_t inst; wasm_trap_t *trap = NULL;
    err = wasmtime_linker_instantiate(linker, cx, module, &inst, &trap);
    if (err || trap) { fail("instantiate", err, trap); goto out; }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    printf("  compiled and instantiated in %.1f ms\n", (t1.tv_sec - t0.tv_sec) * 1e3 + (t1.tv_nsec - t0.tv_nsec) / 1e6);

    wasmtime_extern_t mem; wasmtime_instance_export_get(cx, &inst, "memory", 6, &mem);
    wasmtime_val_t r, a[4];
    if (call(cx, &inst, "name", NULL, 0, &r)) goto out;
    uint8_t *base = wasmtime_memory_data(cx, &mem.of.memory);
    printf("  name: %s\n", base + r.of.i32);
    int n = strlen(input);
    a[0].kind = WASMTIME_I32; a[0].of.i32 = n;
    if (call(cx, &inst, "alloc", a, 1, &r)) goto out;
    int in = r.of.i32;
    if (call(cx, &inst, "alloc", a, 1, &r)) goto out;
    int outp = r.of.i32;
    base = wasmtime_memory_data(cx, &mem.of.memory);          /* re-read: memory may have moved */
    memcpy(base + in, input, n);                              /* copy the input into the sandbox */
    for (int i = 0; i < 4; i++) a[i].kind = WASMTIME_I32;
    a[0].of.i32 = in; a[1].of.i32 = n; a[2].of.i32 = outp; a[3].of.i32 = n;
    int ok = call(cx, &inst, "transform", a, 4, &r) == 0;
    uint64_t left = 0; wasmtime_context_get_fuel(cx, &left);
    if (ok) {
        base = wasmtime_memory_data(cx, &mem.of.memory);
        printf("  output: %.*s\n", r.of.i32, base + outp);
    }
    printf("  fuel used: %llu of %llu\n", (unsigned long long)(FUEL - left), (unsigned long long)FUEL);
out:
    wasmtime_linker_delete(linker); wasmtime_store_delete(store); wasmtime_module_delete(module);
}

static int by_name(const struct dirent **a, const struct dirent **b) { return strcmp((*a)->d_name, (*b)->d_name); }

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: host PLUGIN_DIR TEXT\n"); return 2; }
    setvbuf(stdout, NULL, _IONBF, 0);
    wasm_config_t *cfg = wasm_config_new();
    wasmtime_config_consume_fuel_set(cfg, true);                 /* count instructions */
    wasm_engine_t *engine = wasm_engine_new_with_config(cfg);
    struct dirent **list; int n = scandir(argv[1], &list, NULL, by_name);
    for (int i = 0; i < n; i++) {
        size_t l = strlen(list[i]->d_name);
        if (l > 5 && !strcmp(list[i]->d_name + l - 5, ".wasm")) {
            char path[512]; snprintf(path, sizeof path, "%s/%s", argv[1], list[i]->d_name);
            run_plugin(engine, path, argv[2]);
        }
    }
    printf("host: all plugins done, host still running\n");
    wasm_engine_delete(engine);
    return 0;
}
