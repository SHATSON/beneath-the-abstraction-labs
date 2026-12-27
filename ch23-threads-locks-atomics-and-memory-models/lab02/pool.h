/* pool.h - a fixed-size thread pool with a FIFO work queue */
#ifndef POOL_H
#define POOL_H
#include <pthread.h>

struct task {
	void (*fn)(void *);
	void *arg;
	struct task *next;
};

struct pool {
	pthread_mutex_t lock;
	pthread_cond_t work;		/* signalled when a task is queued, or on shutdown */
	pthread_cond_t idle;		/* signalled when the last outstanding task finishes */
	struct task *head, *tail;
	long pending;			/* queued + running */
	int shutdown;
	int nthreads;
	pthread_t *threads;
};

int  pool_init(struct pool *p, int nthreads);
int  pool_submit(struct pool *p, void (*fn)(void *), void *arg);
void pool_wait(struct pool *p);		/* until every submitted task has finished */
void pool_destroy(struct pool *p);	/* finish queued work, stop the threads */
#endif
