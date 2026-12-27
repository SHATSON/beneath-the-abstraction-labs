/* slack.c: run a program with 1 ns of timer slack */
#include <sys/prctl.h>
#include <unistd.h>
int main(int c,char**v){prctl(PR_SET_TIMERSLACK,1UL);execv(v[1],v+1);return 1;}
