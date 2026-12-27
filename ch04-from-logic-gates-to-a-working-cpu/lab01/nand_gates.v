// nand_gates.v - every basic gate built from NAND alone.
`timescale 1ns/1ps
`default_nettype none
module nand2(input a, b, output y);
    assign y = ~(a & b);
endmodule

module not_n(input a, output y);
    nand2 g(.a(a), .b(a), .y(y));
endmodule

module and_n(input a, b, output y);
    wire t;
    nand2 g1(.a(a), .b(b), .y(t));
    not_n g2(.a(t), .y(y));
endmodule

module or_n(input a, b, output y);
    wire na, nb;
    not_n g1(.a(a), .y(na));
    not_n g2(.a(b), .y(nb));
    nand2 g3(.a(na), .b(nb), .y(y));      // De Morgan: a|b = ~(~a & ~b)
endmodule

module xor_n(input a, b, output y);         // the classic four-NAND XOR
    wire t, u, v;
    nand2 g1(.a(a), .b(b), .y(t));
    nand2 g2(.a(a), .b(t), .y(u));
    nand2 g3(.a(b), .b(t), .y(v));
    nand2 g4(.a(u), .b(v), .y(y));
endmodule

module mux2_n(input a, b, sel, output y);   // y = sel ? b : a
    wire ns, t, u;
    not_n g1(.a(sel), .y(ns));
    nand2 g2(.a(a), .b(ns), .y(t));
    nand2 g3(.a(b), .b(sel), .y(u));
    nand2 g4(.a(t), .b(u), .y(y));
endmodule
