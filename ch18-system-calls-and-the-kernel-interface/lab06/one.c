/* one.c: make one getppid() and one 1-byte read() between markers in the ftrace buffer */
#include <fcntl.h>
#include <string.h>
#include <unistd.h>
static int marker;
static void mark(const char *s) { (void)!write(marker, s, strlen(s)); }
int main(void)
{
	marker = open("/sys/kernel/tracing/trace_marker", O_WRONLY);
	int z = open("/dev/zero", O_RDONLY); char c;
	getppid(); (void)!read(z, &c, 1);                      /* warm up: fault in code and data */
	mark("BEGIN getppid"); getppid(); mark("END getppid");
	mark("BEGIN read"); (void)!read(z, &c, 1); mark("END read");
	return 0;
}
