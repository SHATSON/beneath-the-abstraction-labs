/* mp_codegen.c - message passing in C11, compiled for x86-64 and AArch64 to compare */
#include <stdatomic.h>

atomic_int data, flag;

void writer_relaxed(void) { atomic_store_explicit(&data, 42, memory_order_relaxed);
                            atomic_store_explicit(&flag, 1, memory_order_relaxed); }
int  reader_relaxed(void) { while (!atomic_load_explicit(&flag, memory_order_relaxed)) ;
                            return atomic_load_explicit(&data, memory_order_relaxed); }

void writer_release(void) { atomic_store_explicit(&data, 42, memory_order_relaxed);
                            atomic_store_explicit(&flag, 1, memory_order_release); }
int  reader_acquire(void) { while (!atomic_load_explicit(&flag, memory_order_acquire)) ;
                            return atomic_load_explicit(&data, memory_order_relaxed); }

void writer_seqcst(void)  { atomic_store(&data, 42); atomic_store(&flag, 1); }
void fence_seqcst(void)   { atomic_thread_fence(memory_order_seq_cst); }
