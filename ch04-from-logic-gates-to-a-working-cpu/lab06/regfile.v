// regfile.v - the RV32I register file: 32 x 32 bits, two read ports, one write port.
// Register x0 always reads as zero, no matter what is written to it.
`default_nettype none
module regfile (
    input  wire        clk,
    input  wire        we,
    input  wire [4:0]  rs1, rs2, rd,
    input  wire [31:0] wdata,
    output wire [31:0] rdata1, rdata2
);
    reg [31:0] regs [1:31];                       // x1..x31; there is no storage for x0

    always @(posedge clk)
        if (we && rd != 5'd0) regs[rd] <= wdata;

    assign rdata1 = (rs1 == 5'd0) ? 32'd0 : regs[rs1];
    assign rdata2 = (rs2 == 5'd0) ? 32'd0 : regs[rs2];

`ifdef FORMAL
    // Pick one register, any register: the solver considers every choice at once.
    (* anyconst *) reg [4:0] watch;
    reg [31:0] shadow;                            // what that register should contain
    always @(posedge clk)
        if (we && rd == watch) shadow <= wdata;

    always @* begin
        // Property 1: x0 reads as zero on both ports.
        assert (rs1 != 0 || rdata1 == 0);
        assert (rs2 != 0 || rdata2 == 0);
        // Property 2: the watched register always holds the last value written to it,
        // and both read ports return it.
        if (watch != 0) begin
            assert (regs[watch] == shadow);
            if (rs1 == watch) assert (rdata1 == shadow);
            if (rs2 == watch) assert (rdata2 == shadow);
        end
    end
    // At time zero, no write has happened yet: start the register and its shadow equal.
    initial assume (watch == 0 || regs[watch] == shadow);
`endif
endmodule
