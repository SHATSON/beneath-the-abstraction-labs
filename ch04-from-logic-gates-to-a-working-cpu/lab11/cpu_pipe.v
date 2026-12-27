// cpu_pipe.v - a five-stage pipelined RV32I processor.
//   IF : present the fetch address; the synchronous instruction memory returns the
//        instruction one cycle later (the memory's output register is the IF/ID register)
//   ID : decode, read registers, detect load-use hazards
//   EX : ALU, forwarding, branch/jump resolution, present load/store address to memory
//   MEM: the synchronous data memory returns load data; align it
//   WB : write the register file
// Hazards: data hazards are forwarded from MEM and WB; a load followed by an instruction
// that uses its result stalls one cycle; taken branches and jumps flush one instruction.
`default_nettype none
module cpu_pipe #(parameter RESET_PC = 32'h8000_0000) (
    input  wire        clk, rst,
    output wire [31:0] imem_addr,      // read at the next rising edge
    input  wire [31:0] imem_data,      // instruction at the address presented last cycle
    output wire [31:0] dmem_addr,
    output wire [31:0] dmem_wdata,
    output wire [3:0]  dmem_wstrb,
    input  wire [31:0] dmem_rdata,     // data at the address presented last cycle
    output wire        retire,         // an instruction completed this cycle
    output wire        stall_out,      // a load-use bubble was inserted this cycle
    output wire        flush_out       // a taken branch/jump discarded a fetched instruction
);
    localparam OP_LUI = 7'h37, OP_AUIPC = 7'h17, OP_JAL = 7'h6f, OP_JALR = 7'h67,
               OP_BRANCH = 7'h63, OP_LOAD = 7'h03, OP_STORE = 7'h23,
               OP_IMM = 7'h13, OP_REG = 7'h33;

    // Signals from later stages that earlier stages need (declared up front).
    wire        redirect;              // EX: a taken branch or jump
    wire [31:0] redirect_pc;
    wire        stall;                 // ID: load-use hazard
    reg         wb_valid, wb_we;
    reg  [4:0]  wb_rd;
    reg  [31:0] wb_data;

    // ======================= IF / ID =======================
    reg  [31:0] id_pc;                 // address of the instruction now arriving from memory
    reg         id_valid;
    wire [31:0] insn = imem_data;

    assign imem_addr = rst      ? RESET_PC    :
                       redirect ? redirect_pc :
                       stall    ? id_pc       :       // fetch the same instruction again
                                  id_pc + 32'd4;
    always @(posedge clk) begin
        if (rst)           begin id_pc <= RESET_PC;    id_valid <= 1'b1; end
        else if (redirect) begin id_pc <= redirect_pc; id_valid <= 1'b1; end
        else if (!stall)   begin id_pc <= id_pc + 32'd4; end
    end

    // Decode
    wire [6:0] opcode = insn[6:0];
    wire [4:0] rd = insn[11:7], rs1 = insn[19:15], rs2 = insn[24:20];
    wire [2:0] funct3 = insn[14:12];
    wire uses_rs1 = !(opcode == OP_LUI || opcode == OP_AUIPC || opcode == OP_JAL);
    wire uses_rs2 = (opcode == OP_REG || opcode == OP_BRANCH || opcode == OP_STORE);
    wire writes_rd = (opcode == OP_LUI || opcode == OP_AUIPC || opcode == OP_JAL ||
                      opcode == OP_JALR || opcode == OP_LOAD || opcode == OP_IMM ||
                      opcode == OP_REG) && rd != 5'd0;
    reg [31:0] imm;
    always @* case (opcode)
        OP_STORE:          imm = {{21{insn[31]}}, insn[30:25], insn[11:7]};
        OP_BRANCH:         imm = {{20{insn[31]}}, insn[7], insn[30:25], insn[11:8], 1'b0};
        OP_LUI, OP_AUIPC:  imm = {insn[31:12], 12'b0};
        OP_JAL:            imm = {{12{insn[31]}}, insn[19:12], insn[20], insn[30:21], 1'b0};
        default:           imm = {{21{insn[31]}}, insn[30:20]};           // I-type
    endcase
    wire [3:0] alu_op = (opcode == OP_REG) ? {insn[30], funct3} :
                        (opcode == OP_IMM) ? {(funct3 == 3'b101) & insn[30], funct3} : 4'b0000;

    // Register file, with a bypass for the value being written back this very cycle.
    wire [31:0] rf1, rf2;
    regfile rf(.clk(clk), .we(wb_valid && wb_we), .rs1(rs1), .rs2(rs2), .rd(wb_rd),
               .wdata(wb_data), .rdata1(rf1), .rdata2(rf2));
    wire [31:0] id_rv1 = (wb_valid && wb_we && wb_rd == rs1) ? wb_data : rf1;
    wire [31:0] id_rv2 = (wb_valid && wb_we && wb_rd == rs2) ? wb_data : rf2;

    // ======================= ID / EX =======================
    reg        ex_valid, ex_we;
    reg [31:0] ex_pc, ex_rv1, ex_rv2, ex_imm;
    reg [4:0]  ex_rd, ex_rs1, ex_rs2;
    reg [6:0]  ex_opcode;
    reg [2:0]  ex_funct3;
    reg [3:0]  ex_alu_op;

    // Load-use hazard: the instruction in EX is a load whose result ID needs right now.
    assign stall = id_valid && ex_valid && ex_opcode == OP_LOAD && ex_we &&
                   ((uses_rs1 && rs1 == ex_rd) || (uses_rs2 && rs2 == ex_rd));

    always @(posedge clk) begin
        ex_valid <= !rst && id_valid && !redirect && !stall;   // otherwise insert a bubble
        ex_pc <= id_pc;   ex_rd <= rd;   ex_rs1 <= uses_rs1 ? rs1 : 5'd0;
        ex_rs2 <= uses_rs2 ? rs2 : 5'd0;
        ex_rv1 <= id_rv1; ex_rv2 <= id_rv2; ex_imm <= imm;
        ex_opcode <= opcode; ex_funct3 <= funct3; ex_alu_op <= alu_op; ex_we <= writes_rd;
    end

    // ======================= EX =======================
    reg        mem_valid, mem_we;
    reg [4:0]  mem_rd;
    reg [6:0]  mem_opcode;
    reg [2:0]  mem_funct3;
    reg [31:0] mem_result;            // ALU result, or the address for loads

    // Forwarding: take the newest value of each source register.
    wire fwd_mem1 = mem_valid && mem_we && mem_opcode != OP_LOAD && mem_rd == ex_rs1 && ex_rs1 != 0;
    wire fwd_mem2 = mem_valid && mem_we && mem_opcode != OP_LOAD && mem_rd == ex_rs2 && ex_rs2 != 0;
    wire fwd_wb1  = wb_valid && wb_we && wb_rd == ex_rs1 && ex_rs1 != 0;
    wire fwd_wb2  = wb_valid && wb_we && wb_rd == ex_rs2 && ex_rs2 != 0;
    wire [31:0] a = fwd_mem1 ? mem_result : fwd_wb1 ? wb_data : ex_rv1;
    wire [31:0] b = fwd_mem2 ? mem_result : fwd_wb2 ? wb_data : ex_rv2;

    wire [31:0] alu_y;
    alu alu0(.op(ex_alu_op), .a(a), .b((ex_opcode == OP_REG || ex_opcode == OP_BRANCH) ? b : ex_imm),
             .y(alu_y));

    reg taken;
    always @* case (ex_funct3)
        3'b000:  taken = a == b;
        3'b001:  taken = a != b;
        3'b100:  taken = $signed(a) <  $signed(b);
        3'b101:  taken = $signed(a) >= $signed(b);
        3'b110:  taken = a <  b;
        3'b111:  taken = a >= b;
        default: taken = 1'b0;
    endcase

    wire is_jump = ex_opcode == OP_JAL || ex_opcode == OP_JALR;
    assign redirect = ex_valid && (is_jump || (ex_opcode == OP_BRANCH && taken));
    assign redirect_pc = (ex_opcode == OP_JALR) ? (a + ex_imm) & ~32'd1 : ex_pc + ex_imm;

    wire [31:0] ex_result = (ex_opcode == OP_LUI)   ? ex_imm :
                            (ex_opcode == OP_AUIPC) ? ex_pc + ex_imm :
                            is_jump                 ? ex_pc + 32'd4 : alu_y;

    // Present loads and stores to the synchronous data memory.
    wire [1:0] ex_off = alu_y[1:0];
    assign dmem_addr  = {alu_y[31:2], 2'b00};
    assign dmem_wdata = b << (8 * ex_off);
    assign dmem_wstrb = !(ex_valid && ex_opcode == OP_STORE) ? 4'b0000 :
                        (ex_funct3 == 3'b000) ? 4'b0001 << ex_off :
                        (ex_funct3 == 3'b001) ? 4'b0011 << ex_off : 4'b1111;

    always @(posedge clk) begin
        mem_valid <= !rst && ex_valid;
        mem_we <= ex_we; mem_rd <= ex_rd; mem_opcode <= ex_opcode; mem_funct3 <= ex_funct3;
        mem_result <= ex_result;
    end

    // ======================= MEM =======================
    /* verilator lint_off UNUSEDSIGNAL */
    wire [31:0] shifted = dmem_rdata >> (8 * mem_result[1:0]);
    /* verilator lint_on UNUSEDSIGNAL */
    reg  [31:0] load_val;
    always @* case (mem_funct3)
        3'b000:  load_val = {{24{shifted[7]}},  shifted[7:0]};
        3'b001:  load_val = {{16{shifted[15]}}, shifted[15:0]};
        3'b100:  load_val = {24'b0, shifted[7:0]};
        3'b101:  load_val = {16'b0, shifted[15:0]};
        default: load_val = dmem_rdata;
    endcase

    always @(posedge clk) begin
        wb_valid <= !rst && mem_valid;
        wb_we <= mem_we; wb_rd <= mem_rd;
        wb_data <= (mem_opcode == OP_LOAD) ? load_val : mem_result;
    end

    // ======================= WB =======================
    assign retire    = wb_valid;
    assign stall_out = stall && !redirect;
    assign flush_out = redirect && id_valid;
endmodule
