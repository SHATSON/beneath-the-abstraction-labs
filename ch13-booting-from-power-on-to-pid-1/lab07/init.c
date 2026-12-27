/* init.c - a static PID 1 for the arm64 lab: show what the Device Tree told the kernel. */
#include <stdio.h>
#include <string.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <unistd.h>

static void show(const char *path)
{
    char buf[256] = "";
    FILE *f = fopen(path, "r");
    size_t n = f ? fread(buf, 1, sizeof buf - 1, f) : 0;
    if (f) fclose(f);
    for (size_t i = 0; i + 1 < n; i++) if (buf[i] == 0) buf[i] = ',';   /* string lists */
    printf("  %-45s %s\n", path, f ? buf : "(absent)");
}

int main(void)
{
    mount("proc", "/proc", "proc", 0, NULL);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    printf("init (pid %d) on arm64. The Device Tree says:\n", getpid());
    show("/proc/device-tree/model");
    show("/proc/device-tree/compatible");
    show("/proc/device-tree/chosen/bootargs");
    show("/proc/device-tree/beneath-lab/message");
    show("/proc/device-tree/pl031@9010000/status");
    FILE *c = fopen("/proc/cpuinfo", "r");
    char line[128];
    int cpus = 0;
    while (c && fgets(line, sizeof line, c)) if (!strncmp(line, "processor", 9)) cpus++;
    printf("  CPUs online: %d\n", cpus);
    reboot(RB_POWER_OFF);
    return 0;
}
