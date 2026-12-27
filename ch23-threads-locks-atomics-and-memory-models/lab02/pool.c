/* pool.c - the thread pool */
#include <stdlib.h>
#include "pool.h"

static void *worker(void *arg)
{
	struct pool *p = arg;
	pthread_mutex_lock(&p->lock);
	for (;;) {
		while (!p->head && !p->shutdown)	/* the predicate, re-checked after every wakeup */
			pthread_cond_wait(&p->work, &p->lock);
		if (!p->head)				/* shutdown, and nothing left to do */
			break;
		struct task *t = p->head;
		p->head = t->next;
		if (!p->head) p->tail = NULL;
		pthread_mutex_unlock(&p->lock);		/* never run user code holding the lock */
		t->fn(t->arg);
		free(t);
		pthread_mutex_lock(&p->lock);
		if (--p->pending == 0)
			pthread_cond_broadcast(&p->idle);
	}
	pthread_mutex_unlock(&p->lock);
	return NULL;
}

int pool_init(struct pool *p, int n)
{
	pthread_mutex_init(&p->lock, NULL);
	pthread_cond_init(&p->work, NULL);
	pthread_cond_init(&p->idle, NULL);
	p->head = p->tail = NULL;
	p->pending = 0;
	p->shutdown = 0;
	p->nthreads = n;
	p->threads = calloc(n, sizeof *p->threads);
	for (int i = 0; i < n; i++)
		if (pthread_create(&p->threads[i], NULL, worker, p)) return -1;
	return 0;
}

int pool_submit(struct pool *p, void (*fn)(void *), void *arg)
{
	struct task *t = malloc(sizeof *t);
	if (!t) return -1;
	t->fn = fn;
	t->arg = arg;
	t->next = NULL;
	pthread_mutex_lock(&p->lock);
	if (p->tail) p->tail->next = t; else p->head = t;
	p->tail = t;
	p->pending++;
	pthread_cond_signal(&p->work);			/* one task, one worker */
	pthread_mutex_unlock(&p->lock);
	return 0;
}

void pool_wait(struct pool *p)
{
	pthread_mutex_lock(&p->lock);
	while (p->pending > 0)
		pthread_cond_wait(&p->idle, &p->lock);
	pthread_mutex_unlock(&p->lock);
}

void pool_destroy(struct pool *p)
{
	pthread_mutex_lock(&p->lock);
	p->shutdown = 1;
#ifdef BUG_SIGNAL
	pthread_cond_signal(&p->work);			/* BUG: wakes only one worker */
#else
	pthread_cond_broadcast(&p->work);		/* every worker must see shutdown */
#endif
	pthread_mutex_unlock(&p->lock);
	for (int i = 0; i < p->nthreads; i++)
		pthread_join(p->threads[i], NULL);
	free(p->threads);
	pthread_mutex_destroy(&p->lock);
	pthread_cond_destroy(&p->work);
	pthread_cond_destroy(&p->idle);
}
