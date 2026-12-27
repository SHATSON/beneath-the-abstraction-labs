/* blocker.c - a program whose threads spend their time off-CPU in four different ways:
 *   sleeper: nanosleep 10 ms at a time       reader: waits on a pipe fed every 50 ms
 *   syncer:  write + fsync 4 KB to a file on the ext4 root disk    locker: waits for a mutex held 30 ms at a time
 * Build: gcc -O2 -pthread -o blocker blocker.c       Usage: ./blocker SECS */
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/prctl.h>

static int pfd[2], secs;
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static time_t end;

static void name(const char *n) { prctl(PR_SET_NAME, n); }
static void *sleeper(void *a) { name("sleeper"); struct timespec t = {0, 10000000};
    while (time(NULL) < end) nanosleep(&t, NULL);
    return a; }
static void *feeder(void *a) { name("feeder"); struct timespec t = {0, 50000000};
    while (time(NULL) < end) { nanosleep(&t, NULL); if (write(pfd[1], "x", 1) < 0) break; } return a; }
static void *reader(void *a) { name("reader"); char c;
    while (time(NULL) < end && read(pfd[0], &c, 1) == 1) {}
    return a; }
static void *syncer(void *a) { name("syncer"); char buf[4096]; memset(buf, 'z', sizeof buf);
    int fd = open("/root/blocker.dat", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    while (time(NULL) < end) { if (write(fd, buf, sizeof buf) < 0) break; fsync(fd); } close(fd); return a; }
static void *holder(void *a) { name("holder"); struct timespec t = {0, 30000000};
    while (time(NULL) < end) { pthread_mutex_lock(&m); nanosleep(&t, NULL); pthread_mutex_unlock(&m); sched_yield(); } return a; }
static void *locker(void *a) { name("locker");
    while (time(NULL) < end) { pthread_mutex_lock(&m); pthread_mutex_unlock(&m); } return a; }

int main(int argc, char **argv) {
    secs = argc > 1 ? atoi(argv[1]) : 10;
    end = time(NULL) + secs;
    if (pipe(pfd)) return 1;
    void *(*fn[])(void *) = {sleeper, feeder, reader, syncer, holder, locker};
    pthread_t t[6];
    for (int i = 0; i < 6; i++) pthread_create(&t[i], NULL, fn[i], NULL);
    for (int i = 0; i < 6; i++) if (i != 2) pthread_join(t[i], NULL);
    close(pfd[1]); pthread_join(t[2], NULL);
    return 0;
}
