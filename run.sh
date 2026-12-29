#!/bin/bash
# Reproduce todo. En la máquina Linux x86-64 de medida:   ./run.sh
# Desde otro equipo, por SSH (sincroniza, ejecuta y trae results/): ./run.sh root@HOST
# Pasos sueltos: ./run.sh "" setup images build verify bench report
set -euo pipefail
cd "$(dirname "$0")"
if [ -n "${1:-}" ]; then
  H=$1; shift; R=/root/bench
  rsync -a --exclude results --exclude images --exclude bin --exclude target ./ "$H:$R/"
  ssh -o ServerAliveInterval=30 "$H" "cd $R && ./run.sh '' $*"
  rsync -a "$H:$R/results/" results/; exit
fi
shift || true
[ $# -gt 0 ] || set -- setup images build verify bench report
for s in "$@"; do
  echo "== $s"
  case $s in
    setup) bash scripts/setup.sh ;;
    images) [ -f images/MANIFEST.sha256-pixels ] || python3 scripts/gen_images.py images ;;
    build) bash scripts/build.sh ;;
    verify) python3 scripts/verify.py | tee results/verify.txt ;;
    bench) python3 scripts/bench.py ;;
    report) python3 scripts/report.py ;;
  esac
done
