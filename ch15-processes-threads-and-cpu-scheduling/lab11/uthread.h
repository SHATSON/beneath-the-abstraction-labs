/* uthread.h: an M:N user-level thread library (M user threads on N kernel threads) */
#ifndef UTHREAD_H
#define UTHREAD_H
void uth_create(void (*fn)(void *), void *arg);  /* make a runnable user thread */
void uth_yield(void);                             /* give this kernel thread to another */
int  uth_self_worker(void);                       /* which kernel thread am I on? */
void uth_run(int nworkers);                       /* run until every user thread has returned */
#endif
