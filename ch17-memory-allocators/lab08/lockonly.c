/* lockonly.c: run the global-lock allocator with 1 or 2 threads, for perf stat */
#include <stdio.h>
#include <stdlib.h>
#include "tc.h"
#define LIVE 1000
#define OPS 5000000
static void *worker(void *arg)
{
	void *mine[LIVE]; unsigned r = (unsigned)(size_t)arg;
	for (int i = 0; i < LIVE; i++) mine[i] = locked_alloc();
	for (int i = 0; i < OPS; i++) { r = r * 1103515245 + 12345; int k = (r >> 8) % LIVE; locked_free(mine[k]); mine[k] = locked_alloc(); }
	return NULL;
}
int main(int argc, char **argv)
{
	int nt = atoi(argv[1]); pthread_t t[2];
	for (int i = 0; i < nt; i++) pthread_create(&t[i], NULL, worker, (void *)(size_t)(i + 1));
	for (int i = 0; i < nt; i++) pthread_join(t[i], NULL);
	return 0;
}
