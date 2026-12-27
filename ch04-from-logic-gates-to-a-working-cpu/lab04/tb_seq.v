// tb_seq.v - drive a clock and check the sequential blocks cycle by cycle.
`timescale 1ns/1ps
`default_nettype none
module tb;
    reg clk = 0, rst = 1, en = 0, din = 0;
    always #5 clk = ~clk;                         // 100 MHz: one rising edge every 10 ns

    wire [3:0] count, good, bad;
    counter #(.N(4)) c(.clk(clk), .rst(rst), .en(en), .count(count));
    shift4_good g(.clk(clk), .din(din), .q(good));
    shift4_bad  b(.clk(clk), .din(din), .q(bad));

    integer cycle;
    initial begin
        $dumpfile("seq.vcd");
        $dumpvars(0, tb);
        @(negedge clk) rst = 0; en = 1;           // change inputs away from the rising edge
        $display("cycle din | count | good  bad");
        for (cycle = 0; cycle < 18; cycle = cycle + 1) begin
            din = (cycle == 1);                   // a single 1 travelling down the shift register
            @(negedge clk);
            $display("%5d  %b  |  %2d   | %b  %b", cycle, din, count, good, bad);
        end
        $finish;
    end
endmodule
