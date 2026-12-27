/* burn.c: spin for N seconds, then report how much CPU time we were given */
#include <stdio.h>
#include <stdlib.h>
#include <sched.h>
#include <time.h>
static double now(clockid_t c){struct timespec t;clock_gettime(c,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(int argc,char**argv){
  double secs=argc>1?atof(argv[1]):3; const char*name=argc>2?argv[2]:"burn";
  double w0=now(CLOCK_MONOTONIC), c0=now(CLOCK_THREAD_CPUTIME_ID);
  while(now(CLOCK_MONOTONIC)-w0<secs);
  double w=now(CLOCK_MONOTONIC)-w0, c=now(CLOCK_THREAD_CPUTIME_ID)-c0;
  const char*pol[]={"OTHER","FIFO","RR","BATCH","4","IDLE","DEADLINE"};
  printf("%-10s policy %-8s got %5.1f%% of a CPU (%.2f s of %.2f s)\n",name,pol[sched_getscheduler(0)],100*c/w,c,w);
}
