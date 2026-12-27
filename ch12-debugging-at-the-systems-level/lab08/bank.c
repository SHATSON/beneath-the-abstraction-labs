/* bank.c - two threads transfer money between two accounts. Sometimes it hangs. */
#include <pthread.h>
#include <stdio.h>
#include <unistd.h>

struct account { pthread_mutex_t lock; long balance; };
static struct account a = {PTHREAD_MUTEX_INITIALIZER, 1000}, b = {PTHREAD_MUTEX_INITIALIZER, 1000};

static void transfer(struct account *from, struct account *to, long amount)
{
    pthread_mutex_lock(&from->lock);           /* lock the source...      */
    usleep(100);                               /* (make the window wide)  */
    pthread_mutex_lock(&to->lock);             /* ...then the destination */
    from->balance -= amount;
    to->balance += amount;
    pthread_mutex_unlock(&to->lock);
    pthread_mutex_unlock(&from->lock);
}

static void *a_to_b(void *arg) { for (int i = 0; i < 1000; i++) transfer(&a, &b, 1); return arg; }
static void *b_to_a(void *arg) { for (int i = 0; i < 1000; i++) transfer(&b, &a, 1); return arg; }

int main(void)
{
    pthread_t t1, t2;
    pthread_create(&t1, NULL, a_to_b, NULL);
    pthread_create(&t2, NULL, b_to_a, NULL);
    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    printf("a=%ld b=%ld total=%ld\n", a.balance, b.balance, a.balance + b.balance);
    return 0;
}
