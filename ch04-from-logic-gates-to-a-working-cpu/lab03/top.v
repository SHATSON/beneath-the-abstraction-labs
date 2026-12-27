// top.v - 32-bit wrappers so Yosys sees each adder as its own top module.
`default_nettype none
module rca32(input wire [31:0] a, b, input wire cin, output wire [31:0] sum, output wire cout);
    ripple_adder #(.N(32)) u(.a(a), .b(b), .cin(cin), .sum(sum), .cout(cout));
endmodule
module ks32(input wire [31:0] a, b, input wire cin, output wire [31:0] sum, output wire cout);
    kogge_stone #(.N(32)) u(.a(a), .b(b), .cin(cin), .sum(sum), .cout(cout));
endmodule
module ref32(input wire [31:0] a, b, input wire cin, output wire [31:0] sum, output wire cout);
    assign {cout, sum} = a + b + cin;     // let the tool choose
endmodule
// Instantiating both adders makes Yosys elaborate them with N=32 (see the equivalence step).
module both(input wire [31:0] a, b, input wire cin, output wire [65:0] y);
    rca32 r(.a(a), .b(b), .cin(cin), .sum(y[31:0]),  .cout(y[32]));
    ks32  k(.a(a), .b(b), .cin(cin), .sum(y[64:33]), .cout(y[65]));
endmodule
