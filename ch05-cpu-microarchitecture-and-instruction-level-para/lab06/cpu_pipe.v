-module cpu_pipe #(parameter RESET_PC = 32'h8000_0000) (
+module cpu_pipe #(parameter RESET_PC = 32'h8000_0000, parameter PREDICTOR = 2,
+                  parameter BHT_BITS = 8) (
@@ fetch: one more choice for the next fetch address
-    assign imem_addr = rst      ? RESET_PC    :
-                       redirect ? redirect_pc :
-                       stall    ? id_pc       :       // fetch the same instruction again
-                                  id_pc + 32'd4;
-    always @(posedge clk) begin
-        if (rst)           begin id_pc <= RESET_PC;    id_valid <= 1'b1; end
-        else if (redirect) begin id_pc <= redirect_pc; id_valid <= 1'b1; end
-        else if (!stall)   begin id_pc <= id_pc + 32'd4; end
-    end
+    wire        predict_taken;         // ID: fetch the branch/jump target next (set below)
+    wire [31:0] predict_pc;
+    wire [31:0] fetch_pc = rst      ? RESET_PC    :
+                           redirect ? redirect_pc :
+                           stall    ? id_pc       :       // fetch the same instruction again
+                           predict_taken ? predict_pc :
+                                      id_pc + 32'd4;
+    assign imem_addr = fetch_pc;
+    always @(posedge clk) begin
+        if (rst) id_valid <= 1'b1;
+        id_pc <= fetch_pc;
+    end
@@ decode: make the prediction
+    reg  [1:0] bht [0:(1 << BHT_BITS) - 1];             // 2-bit counters: >= 2 means taken
+    wire [BHT_BITS-1:0] bht_rd_idx = id_pc[BHT_BITS+1:2];
+    wire guess = (PREDICTOR == 1) ? imm[31] :          // negative offset = backward = loop
+                 (PREDICTOR == 2) ? bht[bht_rd_idx][1] : 1'b0;
+    assign predict_taken = PREDICTOR != 0 && id_valid &&
+                           (opcode == OP_JAL || (opcode == OP_BRANCH && guess));
+    assign predict_pc = id_pc + imm;
+    integer k;
+    initial for (k = 0; k < (1 << BHT_BITS); k = k + 1) bht[k] = 2'b01;   // weakly not taken
@@ ID/EX: remember the guess
+    reg        ex_pred;                // ID predicted this instruction taken
+        ex_pred <= predict_taken;
@@ execute: check the guess and train the table
-    wire is_jump = ex_opcode == OP_JAL || ex_opcode == OP_JALR;
-    assign redirect = ex_valid && (is_jump || (ex_opcode == OP_BRANCH && taken));
-    assign redirect_pc = (ex_opcode == OP_JALR) ? (a + ex_imm) & ~32'd1 : ex_pc + ex_imm;
+    wire is_jump = ex_opcode == OP_JAL || ex_opcode == OP_JALR;
+    wire is_branch = ex_opcode == OP_BRANCH;
+    wire actual_taken = is_jump || (is_branch && taken);
+    assign redirect = ex_valid && actual_taken != ex_pred;
+    assign redirect_pc = !actual_taken          ? ex_pc + 32'd4 :     // predicted taken, wasn't
+                         (ex_opcode == OP_JALR) ? (a + ex_imm) & ~32'd1 : ex_pc + ex_imm;
+
+    wire [BHT_BITS-1:0] bht_wr_idx = ex_pc[BHT_BITS+1:2];
+    always @(posedge clk)
+        if (ex_valid && is_branch) begin
+            if (taken  && bht[bht_wr_idx] != 2'b11) bht[bht_wr_idx] <= bht[bht_wr_idx] + 2'b01;
+            if (!taken && bht[bht_wr_idx] != 2'b00) bht[bht_wr_idx] <= bht[bht_wr_idx] - 2'b01;
+        end
