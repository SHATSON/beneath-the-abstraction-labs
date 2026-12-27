# Makefile - build execsnoop: vmlinux.h from the kernel's BTF, the BPF object with clang,
# a skeleton header from the object with bpftool, then the loader linked with libbpf.
BPFTOOL ?= /usr/lib/linux-tools/6.8.0-155-generic/bpftool
ARCH := $(shell uname -m | sed 's/x86_64/x86/')

execsnoop: execsnoop.c execsnoop.skel.h execsnoop.h
	gcc -O2 -Wall -o $@ execsnoop.c -lbpf -lelf -lz

execsnoop.skel.h: execsnoop.bpf.o
	$(BPFTOOL) gen skeleton $< > $@

execsnoop.bpf.o: execsnoop.bpf.c execsnoop.h vmlinux.h
	clang -O2 -g -target bpf -D__TARGET_ARCH_$(ARCH) -c $< -o $@

vmlinux.h:
	$(BPFTOOL) btf dump file /sys/kernel/btf/vmlinux format c > $@

clean:
	rm -f execsnoop execsnoop.skel.h execsnoop.bpf.o vmlinux.h
