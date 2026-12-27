/* tick.c: wake every 1 ms, record how late each wakeup was */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
static long ns(struct timespec t){return t.tv_sec*1000000000L+t.tv_nsec;}
int main(int argc,char**argv){
  int n=argc>1?atoi(argv[1]):2000; long *lat=malloc(n*sizeof(long));
  struct timespec next,now; clock_gettime(CLOCK_MONOTONIC,&next);
  for(int i=0;i<n;i++){
    next.tv_nsec+=1000000; if(next.tv_nsec>=1000000000){next.tv_nsec-=1000000000;next.tv_sec++;}
    clock_nanosleep(CLOCK_MONOTONIC,TIMER_ABSTIME,&next,NULL);
    clock_gettime(CLOCK_MONOTONIC,&now); lat[i]=ns(now)-ns(next);
  }
  int cmp(const void*a,const void*b){long x=*(long*)a,y=*(long*)b;return (x>y)-(x<y);}
  qsort(lat,n,sizeof(long),cmp);
  printf("wakeup lateness over %d periods: min %ld us, median %ld us, p99 %ld us, max %ld us\n",
     n,lat[0]/1000,lat[n/2]/1000,lat[n*99/100]/1000,lat[n-1]/1000);
}
