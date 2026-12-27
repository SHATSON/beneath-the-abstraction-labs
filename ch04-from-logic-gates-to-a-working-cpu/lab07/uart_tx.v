// uart_tx.v - a UART transmitter (8 data bits, no parity, 1 stop bit) as a finite-state machine.
`default_nettype none
`timescale 1ns/1ps
module uart_tx #(parameter CLKS_PER_BIT = 104) (    // 12 MHz / 115200 baud = 104.17
    input  wire       clk, rst,
    input  wire       start,                         // pulse for one cycle with data valid
    input  wire [7:0] data,
    output reg        tx,                            // the serial line; idles high
    output wire       busy
);
    localparam IDLE = 2'd0, START = 2'd1, DATA = 2'd2, STOP = 2'd3;
    reg [1:0]  state;
    reg [15:0] clk_count;                            // clocks spent in the current bit
    reg [2:0]  bit_index;
    reg [7:0]  shift;

    assign busy = (state != IDLE);
    wire bit_done = (clk_count == CLKS_PER_BIT - 1);

    always @(posedge clk) begin
        if (rst) begin
            state <= IDLE; tx <= 1'b1; clk_count <= 0; bit_index <= 0;
        end else begin
            clk_count <= bit_done ? 16'd0 : clk_count + 16'd1;
            case (state)
            IDLE: begin
                tx <= 1'b1;
                clk_count <= 0;
                if (start) begin shift <= data; state <= START; tx <= 1'b0; end
            end
            START: if (bit_done) begin                  // start bit (0) finished
                tx <= shift[0]; state <= DATA; bit_index <= 0;
            end
            DATA: if (bit_done) begin                   // data bits go out LSB first
                if (bit_index == 3'd7) begin tx <= 1'b1; state <= STOP; end
                else begin
                    bit_index <= bit_index + 3'd1;
                    tx <= shift[bit_index + 3'd1];
                end
            end
            STOP: if (bit_done) state <= IDLE;          // stop bit (1) finished
            endcase
        end
    end
endmodule
