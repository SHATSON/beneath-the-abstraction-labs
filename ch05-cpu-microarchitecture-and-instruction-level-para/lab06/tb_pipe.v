`ifndef PRED
  `define PRED 2
`endif
...
    cpu_pipe #(.PREDICTOR(`PRED)) cpu( ... );
...
    $display("[retired %0d, CPI %0d.%03d, load-use stalls %0d, mispredicts %0d]", ...);
