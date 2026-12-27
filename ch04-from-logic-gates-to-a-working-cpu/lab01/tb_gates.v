// tb_gates.v - exhaustively compare the NAND-built gates with Verilog's operators.
`timescale 1ns/1ps
module tb;
    reg a, b, sel;
    wire y_not, y_and, y_or, y_xor, y_mux;
    integer i, errors = 0;

    not_n  u0(.a(a), .y(y_not));
    and_n  u1(.a(a), .b(b), .y(y_and));
    or_n   u2(.a(a), .b(b), .y(y_or));
    xor_n  u3(.a(a), .b(b), .y(y_xor));
    mux2_n u4(.a(a), .b(b), .sel(sel), .y(y_mux));

    initial begin
        $display(" sel a b | not and or xor mux");
        for (i = 0; i < 8; i = i + 1) begin
            {sel, a, b} = i[2:0];
            #1;                                   // let the signals settle
            $display("  %b  %b %b |  %b   %b   %b   %b   %b", sel, a, b, y_not, y_and, y_or, y_xor, y_mux);
            if (y_not !== ~a)            errors = errors + 1;
            if (y_and !== (a & b))       errors = errors + 1;
            if (y_or  !== (a | b))       errors = errors + 1;
            if (y_xor !== (a ^ b))       errors = errors + 1;
            if (y_mux !== (sel ? b : a)) errors = errors + 1;
        end
        if (errors == 0) $display("PASS: all gates match on all 8 input combinations");
        else             $display("FAIL: %0d mismatches", errors);
        $finish;
    end
endmodule
