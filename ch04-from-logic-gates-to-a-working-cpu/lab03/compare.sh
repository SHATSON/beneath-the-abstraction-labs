#!/bin/sh
# compare.sh - gate count and longest path (in gates) for each adder, two ways.
for top in rca32 ks32; do
    for mode in structural optimized; do
        if [ $mode = structural ]; then
            flow="proc; flatten; techmap; opt -purge"        # keep the structure as written
        else
            flow="synth -flatten -top $top; abc -g AND,NAND,OR,NOR,XOR,XNOR,ANDNOT,ORNOT; opt_clean"
        fi
        yosys -q -p "read_verilog adders.v kogge_stone.v top.v; hierarchy -top $top; $flow; \
                     tee -q -o $top.$mode.txt stat; tee -q -a $top.$mode.txt ltp -noff"
        cells=$(awk '/Number of cells/ {print $4}' $top.$mode.txt)
        depth=$(grep -o 'length=[0-9]*' $top.$mode.txt | cut -d= -f2)
        printf "%-6s %-11s %4s gates, longest path %3s gates\n" $top $mode $cells $depth
    done
done
