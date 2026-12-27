// tb_pipe.v - the simulated SoC for the pipelined core. Same memory map as tb_single.v,
// but RAM reads are synchronous (registered), as in a real FPGA block RAM.
`default_nettype none
module tb;
    reg clk = 0, rst = 1;
    always #5 clk = ~clk;

    wire [31:0] imem_addr, dmem_addr, dmem_wdata;
    reg  [31:0] imem_data, dmem_rdata;
    wire [3:0]  dmem_wstrb;
    wire        retire, stall, flush;
    cpu_pipe cpu(.clk(clk), .rst(rst), .imem_addr(imem_addr), .imem_data(imem_data),
                 .dmem_addr(dmem_addr), .dmem_wdata(dmem_wdata), .dmem_wstrb(dmem_wstrb),
                 .dmem_rdata(dmem_rdata), .retire(retire), .stall_out(stall), .flush_out(flush));

    localparam WORDS = 16384;
    reg [31:0] ram [0:WORDS-1];
    wire in_ram_i = imem_addr[31:16] == 16'h8000;
    wire in_ram_d = dmem_addr[31:16] == 16'h8000;

    integer i;
    reg [63:0] cycles = 0, retired = 0, stalls = 0, flushes = 0;
    always @(posedge clk) begin
        imem_data  <= in_ram_i ? ram[imem_addr[15:2]] : 32'h0000_0013;
        dmem_rdata <= in_ram_d ? ram[dmem_addr[15:2]] : 32'h0;
        if (in_ram_d)
            for (i = 0; i < 4; i = i + 1)
                if (dmem_wstrb[i]) ram[dmem_addr[15:2]][8*i +: 8] <= dmem_wdata[8*i +: 8];
        if (!rst) begin
            cycles <= cycles + 1;
            retired <= retired + {63'b0, retire};
            stalls <= stalls + {63'b0, stall};
            flushes <= flushes + {63'b0, flush};
            if (dmem_wstrb != 0 && dmem_addr == 32'h1000_0004) $write("%c", dmem_wdata[7:0]);
            if (dmem_wstrb != 0 && dmem_addr == 32'h1000_0000) begin
                $display("[exit code %0d after %0d cycles]", dmem_wdata >> 1, cycles + 1);
                $display("[retired %0d, CPI %0d.%03d, load-use stalls %0d, flushes %0d]",
                         retired, cycles / retired, (cycles * 1000 / retired) % 1000, stalls, flushes);
                $finish;
            end
            if (cycles > 4_000_000) begin $display("[timeout]"); $finish; end
        end
    end

    reg [1023:0] hexfile;
    initial begin
        if (!$value$plusargs("hex=%s", hexfile)) hexfile = "prog.hex";
        $readmemh(hexfile, ram);
        repeat (2) @(posedge clk);
        @(negedge clk) rst = 0;
    end
endmodule
