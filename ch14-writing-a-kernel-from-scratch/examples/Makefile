# Makefile - build the kernel ELF and a bootable ISO (BIOS and UEFI) with Limine
CC      := gcc
CFLAGS  := -std=gnu11 -O2 -g -Wall -Wextra -ffreestanding -fno-stack-protector -fno-stack-check \
           -fno-pic -fno-pie -fno-omit-frame-pointer -m64 -march=x86-64 -mno-80387 -mno-mmx \
           -mno-sse -mno-sse2 -mno-red-zone -mcmodel=kernel -MMD -MP -DLIMINE_API_REVISION=3
LDFLAGS := -nostdlib -static -z noexecstack -z max-page-size=0x1000 -T linker.ld
LIMINE  := ../limine

SRCS := $(wildcard src/*.c)
ASMS := $(wildcard src/*.asm)
UBINS := $(patsubst user/%.asm,build/user_%.o,$(wildcard user/*.asm))
OBJS := $(SRCS:src/%.c=build/%.o) $(ASMS:src/%.asm=build/%.asm.o) build/font.o $(UBINS)

all: bta.iso

build/%.o: src/%.c
	@mkdir -p build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.asm.o: src/%.asm
	@mkdir -p build
	nasm -f elf64 -g -F dwarf $< -o $@

build/font.o: src/font.psf
	@mkdir -p build
	objcopy -I binary -O elf64-x86-64 -B i386:x86-64 --rename-section .data=.rodata,alloc,load,readonly,data,contents $< $@

build/user_%.o: user/%.asm
	@mkdir -p build
	nasm -f bin $< -o build/$*.bin
	cd build && objcopy -I binary -O elf64-x86-64 -B i386:x86-64 --rename-section .data=.rodata,alloc,load,readonly,data,contents $*.bin user_$*.o

bta.elf: $(OBJS) linker.ld
	ld $(LDFLAGS) $(OBJS) -o $@

initrd.tar: $(wildcard user/*.c user/lib/*) $(wildcard user/etc/*)
	$(MAKE) -C user

bta.iso: bta.elf limine.conf initrd.tar
	rm -rf iso && mkdir -p iso/boot/limine iso/EFI/BOOT
	cp bta.elf iso/boot/
	[ ! -f initrd.tar ] || cp initrd.tar iso/boot/
	cp limine.conf $(LIMINE)/limine-bios.sys $(LIMINE)/limine-bios-cd.bin $(LIMINE)/limine-uefi-cd.bin iso/boot/limine/
	cp $(LIMINE)/BOOTX64.EFI iso/EFI/BOOT/
	xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin -no-emul-boot -boot-load-size 4 \
	    -boot-info-table -hfsplus -apm-block-size 2048 --efi-boot boot/limine/limine-uefi-cd.bin \
	    -efi-boot-part --efi-boot-image --protective-msdos-label iso -o $@ 2>/dev/null
	$(LIMINE)/limine bios-install $@ 2>/dev/null

run: bta.iso
	qemu-system-x86_64 -M q35 -m 256M -cdrom bta.iso -serial stdio -display none -no-reboot

clean:
	rm -rf build iso bta.elf bta.iso

-include $(OBJS:.o=.d)
