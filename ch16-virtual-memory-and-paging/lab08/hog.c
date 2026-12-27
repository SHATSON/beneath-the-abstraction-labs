/* hog.c: allocate and touch memory in steps until told to stop (or killed)
 * usage: hog NAME STEP_MIB MAX_MIB [HOLD_SECONDS]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int main(int argc, char **argv)
{
	long step = atol(argv[2]) << 20, max = atol(argv[3]) << 20, held = 0;
	int hold = argc > 4 ? atoi(argv[4]) : 0;
	setvbuf(stdout, NULL, _IONBF, 0);
	while (held < max) {
		char *p = malloc(step);
		if (!p) { printf("%s: malloc failed at %ld MiB\n", argv[1], held >> 20); break; }
		memset(p, 1, step);                    /* touch it: only touched memory is charged */
		held += step;
		printf("%s: %ld MiB\n", argv[1], held >> 20);
		usleep(20000);
	}
	sleep(hold);
	printf("%s: done, holding %ld MiB\n", argv[1], held >> 20);
	return 0;
}
