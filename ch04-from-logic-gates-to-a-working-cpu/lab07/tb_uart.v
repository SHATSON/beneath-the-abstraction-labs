// tb_uart.v - send a string through uart_tx and decode the serial line like a real receiver.
`timescale 1ns/1ps
`default_nettype none
module tb;
    localparam CPB = 16;                              // small value keeps the simulation short
    reg clk = 0, rst = 1, start = 0;
    reg [7:0] data;
    wire tx, busy;
    always #5 clk = ~clk;

    uart_tx #(.CLKS_PER_BIT(CPB)) dut(.clk(clk), .rst(rst), .start(start), .data(data), .tx(tx), .busy(busy));

    // Receiver model: wait for the falling edge of a start bit, then sample mid-bit.
    reg [7:0] rx;
    integer i, errors = 0, nbytes = 0;
    reg [8*16-1:0] received = 0;
    initial forever begin
        @(negedge tx);
        repeat (CPB / 2) @(posedge clk);
        if (tx !== 1'b0) begin $display("glitch: start bit not low at mid-bit"); errors = errors + 1; end
        for (i = 0; i < 8; i = i + 1) begin
            repeat (CPB) @(posedge clk);
            rx[i] = tx;
        end
        repeat (CPB) @(posedge clk);
        if (tx !== 1'b1) begin $display("framing error on byte %0d", nbytes); errors = errors + 1; end
        received = {received[8*15-1:0], rx};
        nbytes = nbytes + 1;
    end

    task send(input [7:0] b);
        begin
            @(negedge clk); data = b; start = 1;
            @(negedge clk); start = 0;
            wait (!busy);
        end
    endtask

    integer t0, k;
    reg [8*12-1:0] msg = "Hello, UART\n";
    initial begin
        repeat (3) @(negedge clk); rst = 0;
        t0 = $time;
        for (k = 11; k >= 0; k = k - 1) send(msg[k*8 +: 8]);
        repeat (2 * CPB) @(posedge clk);
        $write("received %0d bytes: %s", nbytes, received[8*12-1:0]);
        $display("clocks per byte: %0d (10 bits x %0d)", ($time - t0) / 10 / 12, CPB);
        if (errors == 0 && received[8*12-1:0] == msg) $display("PASS");
        else $display("FAIL (%0d errors)", errors);
        $finish;
    end
endmodule
