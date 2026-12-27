# Makefile - firmware, simulation, synthesis, place-and-route and bitstream for the iCE40.
RV      = riscv64-unknown-elf
RTL     = soc.v cpu_pipe.v alu.v regfile.v uart_tx.v
CELLS   = /usr/share/yosys/ice40/cells_sim.v   # Yosys's simulation models of iCE40 cells

all: soc.bin

firmware.hex: firmware.c crt0.S link.ld
	$(RV)-gcc -march=rv32i -mabi=ilp32 -Os -ffreestanding -nostdlib -Wall -Wextra \
	    -T link.ld -Wl,--no-warn-rwx-segments -o firmware.elf crt0.S firmware.c
	$(RV)-objcopy -O binary firmware.elf firmware.bin
	python3 bin2hex.py firmware.bin $@ 1024

sim: firmware.hex
	iverilog -g2012 -o soc_rtl tb_soc.v $(RTL) && vvp -n soc_rtl

gatesim: firmware.hex
	yosys -q -p 'read_verilog $(RTL); chparam -set CLKS_PER_BIT 8 soc; synth_ice40 -top soc; write_verilog -noattr soc_gates.v'
	iverilog -g2012 -DGATE_LEVEL -o soc_gl tb_soc.v soc_gates.v $(CELLS) 2>/dev/null && vvp -n soc_gl

soc.json: $(RTL) firmware.hex
	yosys -q -l synth.log -p 'read_verilog $(RTL); chparam -set CLKS_PER_BIT 104 soc; synth_ice40 -top soc -json $@'

soc.asc: soc.json icebreaker.pcf
	nextpnr-ice40 -q -l pnr.log --up5k --package sg48 --pcf icebreaker.pcf --freq 12 --json soc.json --asc $@

soc.bin: soc.asc
	icepack $< $@

clean:
	rm -f firmware.elf firmware.bin soc_rtl soc_gl soc_gates.v soc.json soc.asc soc.bin *.log
