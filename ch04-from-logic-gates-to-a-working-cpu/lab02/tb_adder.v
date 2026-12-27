// tb_adder.v - test the 8-bit ripple adder on all 2^17 inputs, then record a waveform.
`timescale 1ns/1ps
`default_nettype none
module tb;
    reg  [7:0] a, b;
    reg        cin;
    wire [7:0] sum;
    wire       cout;
    integer    i, errors = 0;

    ripple_adder #(.N(8)) dut(.a(a), .b(b), .cin(cin), .sum(sum), .cout(cout));

    initial begin
        for (i = 0; i < (1 << 17); i = i + 1) begin
            {cin, a, b} = i[16:0];
            #1;
            if ({cout, sum} !== a + b + cin) begin
                if (errors < 5) $display("FAIL: %0d + %0d + %0d = %0d, got %0d", a, b, cin, a + b + cin, {cout, sum});
                errors = errors + 1;
            end
        end
        $display("%0d cases, %0d errors", i, errors);

        // Watch the carry ripple: 0xFF + 0x01 must carry through all 8 bits.
        $dumpfile("ripple.vcd");
        $dumpvars(0, tb);
        a = 8'h00; b = 8'h00; cin = 0; #10;
        a = 8'hFF; b = 8'h01;          #10;
        $finish;
    end
endmodule
