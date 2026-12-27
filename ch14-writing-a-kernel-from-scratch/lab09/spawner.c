/* spawner.c - start another program and wait for it */
#include "lib/ulib.h"

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    char *args[] = { "/bin/hello", "one", "two words", NULL };
    int pid = spawn("/bin/hello", args);
    printf("spawner: started pid %d, waiting\n", pid);
    int status = wait(pid);
    printf("spawner: pid %d exited with status %d\n", pid, status);
    printf("spawner: spawn of a missing file returns %d\n", spawn("/bin/nothing", args));
    return 0;
}
