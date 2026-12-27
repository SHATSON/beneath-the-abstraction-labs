/* ledger.c - the crash happens long after the bug. */
#include <stdio.h>

#define N 8
struct account { int id; int balance; };
static struct {
    struct account accounts[N];
    struct account *audit_target;                     /* the account the audit reports on */
} db;

static void apply(int idx, int amount)
{
    db.accounts[idx].balance += amount;               /* no bounds check */
}

int main(void)
{
    for (int i = 0; i < N; i++) db.accounts[i] = (struct account){100 + i, 1000};
    db.audit_target = &db.accounts[3];
    int ops[][2] = {{2, -50}, {5, 120}, {8, 4096}, {1, -10}, {3, 75}};   /* index 8 is out of range */
    for (int k = 0; k < 5; k++) apply(ops[k][0], ops[k][1]);
    for (int i = 0; i < 1000; i++) apply(i % N, 1);   /* lots of unrelated work */
    printf("audit: account %d has %d\n", db.audit_target->id, db.audit_target->balance);
    return 0;
}
