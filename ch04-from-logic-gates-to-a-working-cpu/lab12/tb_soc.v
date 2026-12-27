// tb_soc.v - simulate the FPGA system and decode its UART output like a terminal would.
// Works on the RTL (soc.v) and on the gate-level netlist that synthesis produces.
`timescale 1ns/1ps
`default_nettype none
module tb;
    localparam CPB = 8;                               // fast UART for simulation
    reg clk = 0;
    always #41.667 clk = ~clk;                       // 12 MHz
    wire tx;
    wire [1:0] led_n;
`ifdef GATE_LEVEL
    soc dut(.clk(clk), .uart_tx(tx), .led_n(led_n));  // parameters were fixed at synthesis
`else
    soc #(.CLKS_PER_BIT(CPB)) dut(.clk(clk), .uart_tx(tx), .led_n(led_n));
`endif

    reg [7:0] c;
    integer i, nl = 0, cycles = 0;
    always @(posedge clk) cycles <= cycles + 1;
    initial forever begin                            // UART receiver: sample mid-bit
        @(negedge tx);
        repeat (CPB / 2) @(posedge clk);
        for (i = 0; i < 8; i = i + 1) begin repeat (CPB) @(posedge clk); c[i] = tx; end
        repeat (CPB) @(posedge clk);
        if (c != 8'h0d) $write("%c", c);
        if (c == 8'h0a) begin
            nl = nl + 1;
            if (nl == 2) begin $display("[%0d clock cycles]", cycles); $finish; end
        end
    end
    always @(posedge clk) if (cycles > 600_000) begin $display("[timeout]"); $finish; end
endmodule
