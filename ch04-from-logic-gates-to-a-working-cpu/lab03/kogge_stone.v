// kogge_stone.v - an N-bit parallel-prefix (Kogge-Stone) adder. N must be a power of two.
`default_nettype none
module kogge_stone #(parameter N = 32) (
    input  wire [N-1:0] a, b,
    input  wire         cin,
    output wire [N-1:0] sum,
    output wire         cout
);
    localparam L = $clog2(N);
    // g[k][i], p[k][i]: does bits [i .. i-2^k+1] generate / propagate a carry?
    wire [N-1:0] g [0:L];
    wire [N-1:0] p [0:L];

    // Fold cin in as a "generate" at bit 0 so the prefix tree handles it.
    assign g[0] = (a & b) | {{(N-1){1'b0}}, cin & (a[0] ^ b[0])};
    assign p[0] = a ^ b;

    genvar k, i;
    generate
        for (k = 0; k < L; k = k + 1) begin : level
            for (i = 0; i < N; i = i + 1) begin : node
                if (i >= (1 << k)) begin : combine          // (g,p) o (g',p') = (g | p&g', p&p')
                    assign g[k+1][i] = g[k][i] | (p[k][i] & g[k][i - (1 << k)]);
                    assign p[k+1][i] = p[k][i] & p[k][i - (1 << k)];
                end else begin : pass
                    assign g[k+1][i] = g[k][i];
                    assign p[k+1][i] = p[k][i];
                end
            end
        end
    endgenerate

    // Carry into bit i is the group-generate of bits [i-1 .. 0].
    wire [N:0] c = {g[L], cin};
    assign sum  = p[0] ^ c[N-1:0];
    assign cout = c[N];
endmodule
