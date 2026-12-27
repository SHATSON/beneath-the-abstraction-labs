/* opener.c: open files three ways */
#include <fcntl.h>
#include <stdio.h>
#include <sys/syscall.h>
#include <unistd.h>
int main(void)
{
	int fd = open("/etc/hostname", O_RDONLY); close(fd);                 /* the libc function */
	FILE *f = fopen("/etc/os-release", "r"); fclose(f);                 /* stdio, which opens internally */
	fd = syscall(SYS_openat, AT_FDCWD, "/etc/passwd", O_RDONLY); close(fd);  /* the system call itself */
	puts("opened three files");
	return 0;
}
