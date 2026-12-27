// tb_ripple.v - with 1 ns per gate, watch the carry ripple through 0xFF + 0x01 (applied at t=20).
`timescale 1ns/1ns
`default_nettype none
module tb;
    reg  [7:0] a = 0, b = 0;
    reg        cin = 0;
    wire [7:0] sum;
    wire       cout;
    ripple_adder #(.N(8)) dut(.a(a), .b(b), .cin(cin), .sum(sum), .cout(cout));

    initial begin
        $dumpfile("ripple.vcd");
        $dumpvars(0, tb);
        #20;
        $monitor("t=%0t ns  cout=%b sum=%b", $time, cout, sum);
        a = 8'hFF; b = 8'h01;
        #20 $finish;
    end
endmodule
