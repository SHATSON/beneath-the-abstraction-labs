# user/Makefile - build the user programs and pack them into the ramdisk
CFLAGS := -std=gnu11 -O2 -Wall -Wextra -ffreestanding -fno-stack-protector -fno-pic -fno-pie \
          -mno-sse -mno-sse2 -mno-red-zone -fno-builtin
PROGS := $(patsubst %.c,%,$(wildcard *.c))

all: ../initrd.tar

%: %.c lib/ulib.c lib/ulib.h lib/syscall.h lib/user.ld
	gcc $(CFLAGS) -nostdlib -static -no-pie -Wl,-T,lib/user.ld,--build-id=none $< lib/ulib.c -o $@

../initrd.tar: $(PROGS) etc/motd
	rm -rf root && mkdir -p root/bin root/etc
	cp $(PROGS) root/bin/ && cp etc/* root/etc/
	tar --format=ustar -C root -cf $@ bin etc

clean:
	rm -rf $(PROGS) root ../initrd.tar
