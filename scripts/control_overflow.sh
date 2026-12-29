#!/bin/bash
# Control: bucle simple de Blood con y sin comprobación de desbordamiento; C sin contracción FMA (como Blood).
# Uso, tras build: scripts/control_overflow.sh  -> results/control_overflow.csv
set -euo pipefail
cd "$(dirname "$0")/.."; ROOT=$PWD; export PATH=$HOME/.blood/bin:$PATH BLOOD_CC=${CC:-clang-21}
cp blood-simple/package.lock controls/blood-simple-wrap/ 2>/dev/null || true
(cd controls/blood-simple-wrap && blood build --release -o $ROOT/bin/blood_simple_wrap)
$BLOOD_CC -O3 -march=x86-64-v3 -ffp-contract=off c/simple.c -o bin/c_simple_v3_nofma -lpng -lm
echo "vuelta,variante,ns" > results/control_overflow.csv
for r in $(seq 0 9); do
  V="blood_simple blood_simple_wrap c_simple_v3 c_simple_v3_nofma"; [ $((r % 2)) = 0 ] || V=$(echo $V | tac -s' ' | xargs)
  for v in $V; do echo "$r,$v,$(taskset -c 2 bin/$v kernel 1 images/00_*.png | cut -d, -f4)" >> results/control_overflow.csv; done
done
python3 - <<P
import csv,statistics as s,collections
d=collections.defaultdict(list)
for r in csv.DictReader(open("results/control_overflow.csv")): d[r["variante"]].append(int(r["ns"])/1e6)
for k,v in d.items(): print(f"{k}: mediana {s.median(v):.0f} ms, desv {s.stdev(v):.0f}, n={len(v)}")
P
