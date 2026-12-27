// soc.v - a complete system for a Lattice iCE40 UP5K: the pipelined core, 4 KiB of block
// RAM, a UART transmitter and an LED register.
//   0x8000_0000  RAM, 4 KiB (program loaded at synthesis time from firmware.hex)
//   0x1000_0004  UART data   (write a byte to send it)
//   0x1000_0008  UART status (bit 0 = busy)
//   0x1000_000c  LEDs        (bits 1:0)
`default_nettype none
module soc #(parameter CLKS_PER_BIT = 104, parameter FIRMWARE = "firmware.hex") (
    input  wire       clk,             // 12 MHz on the iCEBreaker board
    output wire       uart_tx,
    output wire [1:0] led_n            // active-low LEDs
);
    // Power-on reset: hold reset for 16 cycles after configuration.
    reg [4:0] por = 0;
    wire rst = !por[4];
    always @(posedge clk) if (rst) por <= por + 5'd1;

    wire [31:0] imem_addr, dmem_addr, dmem_wdata;
    wire [3:0]  dmem_wstrb;
    reg  [31:0] imem_data, ram_rdata;
    /* verilator lint_off UNUSEDSIGNAL */
    wire retire, stall, flush;
    /* verilator lint_on UNUSEDSIGNAL */
    wire [31:0] dmem_rdata;
    cpu_pipe cpu(.clk(clk), .rst(rst), .imem_addr(imem_addr), .imem_data(imem_data),
                 .dmem_addr(dmem_addr), .dmem_wdata(dmem_wdata), .dmem_wstrb(dmem_wstrb),
                 .dmem_rdata(dmem_rdata), .retire(retire), .stall_out(stall), .flush_out(flush));

    // Two copies of the same RAM, so instruction fetch and data access can happen in the
    // same cycle. Every store writes both copies, so they never disagree.
    reg [31:0] iram [0:1023];
    reg [31:0] dram [0:1023];
    initial begin
        $readmemh(FIRMWARE, iram);
        $readmemh(FIRMWARE, dram);
    end
    wire is_ram = dmem_addr[31:28] == 4'h8;
    integer i;
    always @(posedge clk) begin
        imem_data <= iram[imem_addr[11:2]];
        ram_rdata <= dram[dmem_addr[11:2]];
        for (i = 0; i < 4; i = i + 1)
            if (is_ram && dmem_wstrb[i]) begin
                iram[dmem_addr[11:2]][8*i +: 8] <= dmem_wdata[8*i +: 8];
                dram[dmem_addr[11:2]][8*i +: 8] <= dmem_wdata[8*i +: 8];
            end
    end

    // Devices
    wire io_write = dmem_wstrb != 4'b0000 && dmem_addr[31:28] == 4'h1;
    wire uart_busy;
    uart_tx #(.CLKS_PER_BIT(CLKS_PER_BIT)) uart(.clk(clk), .rst(rst),
        .start(io_write && dmem_addr[3:0] == 4'h4), .data(dmem_wdata[7:0]),
        .tx(uart_tx), .busy(uart_busy));

    reg [1:0] leds = 0;
    always @(posedge clk) if (io_write && dmem_addr[3:0] == 4'hc) leds <= dmem_wdata[1:0];
    assign led_n = ~leds;

    // Reads: remember what the previous cycle's address selected (the RAM is synchronous).
    reg read_status;
    always @(posedge clk) read_status <= dmem_addr[31:28] == 4'h1 && dmem_addr[3:0] == 4'h8;
    assign dmem_rdata = read_status ? {31'b0, uart_busy} : ram_rdata;
endmodule
