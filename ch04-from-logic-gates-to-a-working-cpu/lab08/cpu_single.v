// cpu_single.v - a single-cycle RV32I processor: every instruction completes in one clock.
// Memory is outside the core. Instruction and data reads are combinational (same cycle);
// stores happen at the rising clock edge.
`default_nettype none
module cpu_single #(parameter RESET_PC = 32'h8000_0000) (
    input  wire        clk, rst,
    output wire [31:0] imem_addr,
    input  wire [31:0] imem_data,
    output wire [31:0] dmem_addr,
    output wire [31:0] dmem_wdata,
    output wire [3:0]  dmem_wstrb,     // one bit per byte lane; all zero = no store
    input  wire [31:0] dmem_rdata,
    output wire        retire          // high when an instruction finishes (every cycle here)
);
    // ---------------- Fetch ----------------
    reg  [31:0] pc;
    wire [31:0] insn = imem_data;
    assign imem_addr = pc;

    // ---------------- Decode ----------------
    wire [6:0] opcode = insn[6:0];
    wire [4:0] rd = insn[11:7], rs1 = insn[19:15], rs2 = insn[24:20];
    wire [2:0] funct3 = insn[14:12];
    wire       funct7_5 = insn[30];

    localparam OP_LUI = 7'h37, OP_AUIPC = 7'h17, OP_JAL = 7'h6f, OP_JALR = 7'h67,
               OP_BRANCH = 7'h63, OP_LOAD = 7'h03, OP_STORE = 7'h23,
               OP_IMM = 7'h13, OP_REG = 7'h33;

    // The five immediate formats, each sign-extended from bit 31.
    wire [31:0] imm_i = {{21{insn[31]}}, insn[30:20]};
    wire [31:0] imm_s = {{21{insn[31]}}, insn[30:25], insn[11:7]};
    wire [31:0] imm_b = {{20{insn[31]}}, insn[7], insn[30:25], insn[11:8], 1'b0};
    wire [31:0] imm_u = {insn[31:12], 12'b0};
    wire [31:0] imm_j = {{12{insn[31]}}, insn[19:12], insn[20], insn[30:21], 1'b0};

    // ---------------- Register file ----------------
    wire [31:0] rv1, rv2, wb_data;
    wire        reg_write = (opcode == OP_LUI) || (opcode == OP_AUIPC) || (opcode == OP_JAL) ||
                            (opcode == OP_JALR) || (opcode == OP_LOAD) || (opcode == OP_IMM) ||
                            (opcode == OP_REG);
    regfile rf(.clk(clk), .we(reg_write && !rst), .rs1(rs1), .rs2(rs2), .rd(rd),
               .wdata(wb_data), .rdata1(rv1), .rdata2(rv2));

    // ---------------- Execute ----------------
    // OP uses {funct7[5], funct3}. OP-IMM does too, except that only shifts look at bit 30:
    // for addi, a negative immediate has bit 30 set and must not turn into "sub".
    wire [3:0]  alu_op = (opcode == OP_REG) ? {funct7_5, funct3} :
                         (opcode == OP_IMM) ? {(funct3 == 3'b101) & funct7_5, funct3} :
                                              4'b0000;            // address arithmetic: add
    wire [31:0] alu_b  = (opcode == OP_REG || opcode == OP_BRANCH) ? rv2 :
                         (opcode == OP_STORE) ? imm_s : imm_i;
    wire [31:0] alu_y;
    alu alu0(.op(alu_op), .a(rv1), .b(alu_b), .y(alu_y));

    reg taken;
    always @* case (funct3)
        3'b000:  taken = rv1 == rv2;                         // beq
        3'b001:  taken = rv1 != rv2;                         // bne
        3'b100:  taken = $signed(rv1) <  $signed(rv2);       // blt
        3'b101:  taken = $signed(rv1) >= $signed(rv2);       // bge
        3'b110:  taken = rv1 <  rv2;                         // bltu
        3'b111:  taken = rv1 >= rv2;                         // bgeu
        default: taken = 1'b0;
    endcase

    // ---------------- Memory ----------------
    wire [1:0] byte_off = alu_y[1:0];
    assign dmem_addr  = {alu_y[31:2], 2'b00};                // word-aligned address
    assign dmem_wdata = rv2 << (8 * byte_off);               // move the data into its byte lane
    assign dmem_wstrb = (opcode != OP_STORE || rst) ? 4'b0000 :
                        (funct3 == 3'b000) ? 4'b0001 << byte_off :          // sb
                        (funct3 == 3'b001) ? 4'b0011 << byte_off :          // sh
                                             4'b1111;                       // sw

    /* verilator lint_off UNUSEDSIGNAL */          // loads use at most the low 16 bits
    wire [31:0] shifted = dmem_rdata >> (8 * byte_off);
    /* verilator lint_on UNUSEDSIGNAL */
    reg  [31:0] load_val;
    always @* case (funct3)
        3'b000:  load_val = {{24{shifted[7]}},  shifted[7:0]};    // lb
        3'b001:  load_val = {{16{shifted[15]}}, shifted[15:0]};   // lh
        3'b100:  load_val = {24'b0, shifted[7:0]};                // lbu
        3'b101:  load_val = {16'b0, shifted[15:0]};               // lhu
        default: load_val = dmem_rdata;                           // lw
    endcase

    // ---------------- Write back ----------------
    wire [31:0] pc_plus4 = pc + 32'd4;
    assign wb_data = (opcode == OP_LUI)   ? imm_u :
                     (opcode == OP_AUIPC) ? pc + imm_u :
                     (opcode == OP_JAL || opcode == OP_JALR) ? pc_plus4 :
                     (opcode == OP_LOAD)  ? load_val : alu_y;

    // ---------------- Next PC ----------------
    wire [31:0] pc_next = (opcode == OP_JAL)  ? pc + imm_j :
                          (opcode == OP_JALR) ? (rv1 + imm_i) & ~32'd1 :
                          (opcode == OP_BRANCH && taken) ? pc + imm_b : pc_plus4;
    always @(posedge clk)
        pc <= rst ? RESET_PC : pc_next;

    assign retire = !rst;
endmodule
