// seq.v - the basic sequential building blocks.
`timescale 1ns/1ps
`default_nettype none

// A register: on each rising clock edge, q takes d (if enabled). Reset is synchronous.
module register #(parameter N = 8) (
    input  wire         clk, rst, en,
    input  wire [N-1:0] d,
    output reg  [N-1:0] q
);
    always @(posedge clk)
        if (rst)     q <= {N{1'b0}};
        else if (en) q <= d;
endmodule

// A counter is a register whose next value is computed from its current one.
module counter #(parameter N = 4) (
    input  wire         clk, rst, en,
    output reg  [N-1:0] count
);
    always @(posedge clk)
        if (rst)     count <= 0;
        else if (en) count <= count + 1'b1;
endmodule

// A 4-stage shift register, written correctly with non-blocking assignments (<=).
module shift4_good(input wire clk, input wire din, output reg [3:0] q);
    always @(posedge clk) begin
        q[0] <= din;
        q[1] <= q[0];
        q[2] <= q[1];
        q[3] <= q[2];
    end
endmodule

// The same thing with blocking assignments (=). Each line sees the value just written
// by the line above, so all four flip-flops collapse into one.
module shift4_bad(input wire clk, input wire din, output reg [3:0] q);
    always @(posedge clk) begin
        q[0] = din;
        q[1] = q[0];
        q[2] = q[1];
        q[3] = q[2];
    end
endmodule
