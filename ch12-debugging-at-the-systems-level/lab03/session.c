/* session.c - something overwrites the session's limit. Who? */
#include <stdio.h>
#include <string.h>

struct session {
    char user[8];
    int  max_requests;          /* should never change after login */
    int  requests;
};

static struct session s = { "", 100, 0 };

static void set_user(const char *name)
{
    strcpy(s.user, name);       /* the culprit, far from where the symptom appears */
}

static void log_request(int n) { s.requests += n; }

int main(void)
{
    const char *users[] = {"ann", "bob", "carol", "administrator"};
    for (int round = 0; round < 4; round++) {
        set_user(users[round]);
        for (int i = 0; i < 10; i++) log_request(1);
    }
    printf("user=%s requests=%d max=%d -> %s\n", s.user, s.requests, s.max_requests,
           s.requests > s.max_requests ? "OVER LIMIT" : "ok");
    return 0;
}
