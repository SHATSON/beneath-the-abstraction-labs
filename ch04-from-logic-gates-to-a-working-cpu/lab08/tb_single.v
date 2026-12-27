// tb_single.v - a tiny "system on chip" for simulation: the core, 64 KiB of RAM, and two
// memory-mapped devices. Run with +trace to print every instruction.
//   0x8000_0000  RAM (program loaded from prog.hex)
//   0x1000_0000  EXIT    : writing (code << 1) | 1 ends the simulation with that code
//   0x1000_0004  CONSOLE : writing a byte prints it
`default_nettype none
module tb;
    reg clk = 0, rst = 1;
    always #5 clk = ~clk;

    wire [31:0] imem_addr, dmem_addr, dmem_wdata, dmem_rdata, imem_data;
    wire [3:0]  dmem_wstrb;
    wire        retire;
    cpu_single cpu(.clk(clk), .rst(rst), .imem_addr(imem_addr), .imem_data(imem_data),
                   .dmem_addr(dmem_addr), .dmem_wdata(dmem_wdata), .dmem_wstrb(dmem_wstrb),
                   .dmem_rdata(dmem_rdata), .retire(retire));

    localparam WORDS = 16384;
    reg [31:0] ram [0:WORDS-1];
    wire in_ram_i = imem_addr[31:16] == 16'h8000;
    wire in_ram_d = dmem_addr[31:16] == 16'h8000;
    assign imem_data  = in_ram_i ? ram[imem_addr[15:2]] : 32'h0000_0013;  // nop outside RAM
    assign dmem_rdata = in_ram_d ? ram[dmem_addr[15:2]] : 32'h0;

    integer i, cycles = 0, trace = 0;
    always @(posedge clk) if (!rst) begin
        cycles <= cycles + 1;
        if (trace) $display("%8d  pc=%08h  insn=%08h", cycles, imem_addr, imem_data);
        if (in_ram_d)
            for (i = 0; i < 4; i = i + 1)
                if (dmem_wstrb[i]) ram[dmem_addr[15:2]][8*i +: 8] <= dmem_wdata[8*i +: 8];
        if (dmem_wstrb != 0 && dmem_addr == 32'h1000_0004) $write("%c", dmem_wdata[7:0]);
        if (dmem_wstrb != 0 && dmem_addr == 32'h1000_0000) begin
            $display("[exit code %0d after %0d cycles]", dmem_wdata >> 1, cycles + 1);
            $finish;
        end
        if (cycles > 2_000_000) begin $display("[timeout]"); $finish; end
    end

    reg [1023:0] hexfile;
    initial begin
        if ($test$plusargs("trace")) trace = 1;
        if (!$value$plusargs("hex=%s", hexfile)) hexfile = "prog.hex";
        for (i = 0; i < WORDS; i = i + 1) ram[i] = 0;
        $readmemh(hexfile, ram);
        repeat (2) @(posedge clk);
        @(negedge clk) rst = 0;
    end
endmodule
