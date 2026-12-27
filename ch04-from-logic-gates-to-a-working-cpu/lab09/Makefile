# Makefile - build main.c for RV32I and run it on the single-cycle core (Verilator).
CC      = riscv64-unknown-elf-gcc
OBJCOPY = riscv64-unknown-elf-objcopy
CFLAGS  = -march=rv32i -mabi=ilp32 -O2 -ffreestanding -nostdlib -Wall -Wextra
LDFLAGS = -T link.ld -Wl,--no-warn-rwx-segments
RTL     = tb_single.v cpu_single.v alu.v regfile.v

run: prog.hex obj_dir/vsingle
	./obj_dir/vsingle +hex=prog.hex

prog.elf: crt0.S main.c mini_printf.c link.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ crt0.S main.c mini_printf.c -lgcc

prog.hex: prog.elf
	$(OBJCOPY) -O binary $< prog.bin
	python3 bin2hex.py prog.bin $@

obj_dir/vsingle: $(RTL)
	verilator --binary -j 4 -Wno-fatal -Wno-lint --top-module tb $(RTL) -o vsingle >/dev/null

clean:
	rm -rf obj_dir prog.elf prog.bin prog.hex
