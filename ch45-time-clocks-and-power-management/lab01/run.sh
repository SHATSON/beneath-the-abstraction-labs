#!/bin/sh
# run.sh - the same measurements with each clock source the kernel offers, then restore the original.
CS=/sys/devices/system/clocksource/clocksource0
orig=$(cat $CS/current_clocksource); echo "available: $(cat $CS/available_clocksource)"
for c in $(cat $CS/available_clocksource); do echo $c > $CS/current_clocksource; ./clocks; echo; done
echo $orig > $CS/current_clocksource
