/* vfio_edu.c - a user-space driver for QEMU's edu device through VFIO (no-IOMMU mode).
 * usage: vfio_edu GROUP PCI-ADDRESS     e.g. vfio_edu /dev/vfio/noiommu-0 0000:00:04.0 */
#include <errno.h>
#include <fcntl.h>
#include <linux/vfio.h>
#include <poll.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

#define die(...) do { fprintf(stderr, __VA_ARGS__); fprintf(stderr, ": %s\n", strerror(errno)); exit(1); } while (0)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec / 1e9; }

int main(int argc, char **argv)
{
	/* 1. a container (an IOMMU context), and the device's group attached to it */
	int container = open("/dev/vfio/vfio", O_RDWR);
	if (container < 0) die("open /dev/vfio/vfio");
	printf("VFIO API version %d\n", ioctl(container, VFIO_GET_API_VERSION));
	int group = open(argv[1], O_RDWR);
	if (group < 0) die("open %s", argv[1]);
	struct vfio_group_status gs = { .argsz = sizeof gs };
	ioctl(group, VFIO_GROUP_GET_STATUS, &gs);
	printf("group viable: %s\n", gs.flags & VFIO_GROUP_FLAGS_VIABLE ? "yes" : "no");
	if (ioctl(group, VFIO_GROUP_SET_CONTAINER, &container)) die("VFIO_GROUP_SET_CONTAINER");
	if (ioctl(container, VFIO_SET_IOMMU, VFIO_NOIOMMU_IOMMU)) die("VFIO_SET_IOMMU");

	/* 2. the device, and its first BAR mapped into our address space */
	int dev = ioctl(group, VFIO_GROUP_GET_DEVICE_FD, argv[2]);
	if (dev < 0) die("VFIO_GROUP_GET_DEVICE_FD");
	struct vfio_device_info di = { .argsz = sizeof di };
	ioctl(dev, VFIO_DEVICE_GET_INFO, &di);
	printf("device: %u regions, %u irq types\n", di.num_regions, di.num_irqs);
	struct vfio_region_info ri = { .argsz = sizeof ri, .index = VFIO_PCI_BAR0_REGION_INDEX };
	if (ioctl(dev, VFIO_DEVICE_GET_REGION_INFO, &ri)) die("GET_REGION_INFO");
	printf("BAR0: size %#llx at file offset %#llx, flags %#x\n", (unsigned long long)ri.size,
	       (unsigned long long)ri.offset, ri.flags);
	volatile uint32_t *regs = mmap(NULL, ri.size, PROT_READ | PROT_WRITE, MAP_SHARED, dev, ri.offset);
	if (regs == MAP_FAILED) die("mmap BAR0");

	/* the PCI command register lives in config space (region 7): turn on memory decoding and bus mastering */
	struct vfio_region_info ci = { .argsz = sizeof ci, .index = VFIO_PCI_CONFIG_REGION_INDEX };
	ioctl(dev, VFIO_DEVICE_GET_REGION_INFO, &ci);
	uint16_t cmd;
	if (pread(dev, &cmd, 2, ci.offset + 4) != 2) die("read config space");
	cmd |= 0x2 | 0x4;			/* memory space enable, bus master enable (MSIs are DMA writes) */
	if (pwrite(dev, &cmd, 2, ci.offset + 4) != 2) die("write config space");

	/* 3. registers, straight from user space: plain loads and stores */
	printf("ID register: %#x\n", regs[0]);
	regs[1] = 0xcafe;
	printf("liveness: wrote 0xcafe, read %#x\n", regs[1]);

	/* 4. an interrupt, delivered to an eventfd */
	int efd = eventfd(0, 0);
	char irqbuf[sizeof(struct vfio_irq_set) + sizeof(int)];
	struct vfio_irq_set *is = (struct vfio_irq_set *)irqbuf;
	is->argsz = sizeof irqbuf;
	is->flags = VFIO_IRQ_SET_DATA_EVENTFD | VFIO_IRQ_SET_ACTION_TRIGGER;
	is->index = VFIO_PCI_MSI_IRQ_INDEX;
	is->start = 0;
	is->count = 1;
	memcpy(is->data, &efd, sizeof efd);
	if (ioctl(dev, VFIO_DEVICE_SET_IRQS, is)) die("VFIO_DEVICE_SET_IRQS (MSI)");

	for (int n = 5; n <= 12; n += 7) {
		double t0 = now();
		regs[0x20 / 4] = 0x80;		/* interrupt when done */
		regs[0x08 / 4] = n;		/* start the factorial */
		struct pollfd p = { efd, POLLIN, 0 };
		int ready = poll(&p, 1, 1000);
		uint64_t count = 0;
		if (ready == 1 && read(efd, &count, sizeof count) != sizeof count) die("read eventfd");
		uint32_t st = regs[0x24 / 4];
		regs[0x64 / 4] = st;		/* acknowledge in the device */
		printf("factorial(%d) = %u: interrupt %s after %.2f ms (eventfd count %llu, irq status %#x)\n",
		       n, regs[0x08 / 4], ready == 1 ? "arrived" : "TIMED OUT", (now() - t0) * 1000,
		       (unsigned long long)count, st);
	}
	return 0;
}
