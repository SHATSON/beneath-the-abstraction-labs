(i32.add (local.get $a) (local.get $b))   ;; folded form, as humans write it
local.get $a                               ;; the instruction sequence it stands for
local.get $b
i32.add
