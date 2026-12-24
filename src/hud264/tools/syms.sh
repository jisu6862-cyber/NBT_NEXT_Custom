#!/bin/sh
# dynamic symbols exported by a car library: "<type> <name>" lines, sorted
f=$1
readelf -W --dyn-syms "$f" 2>/dev/null | awk '($5=="GLOBAL"||$5=="WEAK") && $7!="UND" {print $4, $8}' | sort -u -k2
