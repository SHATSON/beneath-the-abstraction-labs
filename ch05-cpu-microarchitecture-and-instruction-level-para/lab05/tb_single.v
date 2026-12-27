 // tb_single.v - a tiny "system on chip" for simulation: the core, 64 KiB of RAM, and two
 // memory-mapped devices. Run with +trace to print every instruction.
+// Run with +btrace to write every conditional branch to branches.txt as: pc taken backward
+// Run with +itrace to write every instruction to insns.txt as: pc instruction address taken
@@
-    integer i, cycles = 0, trace = 0;
+    integer i, cycles = 0, trace = 0, bfile = 0, ifile = 0;
     always @(posedge clk) if (!rst) begin
         cycles <= cycles + 1;
+        if (bfile && cpu.opcode == 7'h63)                    // a conditional branch
+            $fdisplay(bfile, "%h %0d %0d", imem_addr, cpu.taken, cpu.imm_b[31]);
+        if (ifile)
+            $fdisplay(ifile, "%h %h %h %0d", imem_addr, imem_data, dmem_addr, cpu.taken);
         if (trace) $display("%8d  pc=%08h  insn=%08h", cycles, imem_addr, imem_data);
@@
         if ($test$plusargs("trace")) trace = 1;
+        if ($test$plusargs("btrace")) bfile = $fopen("branches.txt", "w");
+        if ($test$plusargs("itrace")) ifile = $fopen("insns.txt", "w");
