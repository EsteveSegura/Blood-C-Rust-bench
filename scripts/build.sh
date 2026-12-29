#!/bin/bash
# Compila todas las variantes en bin/ y anota tiempo de compilación (limpia) y tamaño en results/build.csv
set -euo pipefail
cd "$(dirname "$0")/.."; ROOT=$PWD
export PATH=$HOME/.cargo/bin:$HOME/.blood/bin:$PATH
CC=${CC:-clang-21}; export BLOOD_CC=$CC
V3="-C target-cpu=x86-64-v3"
mkdir -p bin results
echo "variante,segundos_compilacion,bytes_binario,bytes_strip" > results/build.csv
b() { # nombre, comando...
  local n=$1 t0 t1; shift
  t0=$(date +%s.%N); "$@" > /tmp/build.log 2>&1 || { cat /tmp/build.log; exit 1; }; t1=$(date +%s.%N)
  [ -f bin/$n ] || { echo "falta bin/$n"; exit 1; }
  cp bin/$n /tmp/strip.bin; strip /tmp/strip.bin
  echo "$n,$(echo "$t1 - $t0" | bc | sed 's/^\./0./'),$(stat -c %s bin/$n),$(stat -c %s /tmp/strip.bin)" | tee -a results/build.csv
}
cargo_b() { # nombre, dir, RUSTFLAGS
  rm -rf /tmp/target-$1; (cd $2 && RUSTFLAGS="$3" CARGO_TARGET_DIR=/tmp/target-$1 cargo build --release --locked) && cp /tmp/target-$1/release/$2 bin/$1; }
blood_b() { # nombre, dir, BLOOD_CPU ("" = por defecto)
  (cd $2 && { [ -z "$3" ] || export BLOOD_CPU=$3; } && BLOOD_OBJ_CACHE=0 blood build --release -o $ROOT/bin/$1); }
rm -f bin/*
b c_simple          $CC -O3 c/simple.c -o bin/c_simple -lpng -lm
b c_simple_v3       $CC -O3 -march=x86-64-v3 c/simple.c -o bin/c_simple_v3 -lpng -lm
b c_rewrite         $CC -O3 -march=x86-64-v3 c/rewrite.c -o bin/c_rewrite -lm
for d in rust-simple rust-rewrite; do [ -f $d/Cargo.lock ] || (cd $d && cargo generate-lockfile); (cd $d && cargo fetch -q); done
b rust_simple       cargo_b rust_simple rust-simple ""
b rust_simple_v3    cargo_b rust_simple_v3 rust-simple "$V3"
b rust_rewrite      cargo_b rust_rewrite rust-rewrite "$V3"
b blood_simple           blood_b blood_simple blood-simple ""
b blood_simple_generic   blood_b blood_simple_generic blood-simple generic
b blood_rewrite          blood_b blood_rewrite blood-rewrite ""
b blood_rewrite_generic  blood_b blood_rewrite_generic blood-rewrite generic
{
  echo "fecha: $(date -u +%FT%TZ)"; echo "kernel: $(uname -r)"; . /etc/os-release; echo "SO: $PRETTY_NAME"
  echo "CPU: $(lscpu | sed -n 's/^Model name: *//p' | head -1), $(nproc) vCPU"
  echo "clang: $($CC --version | head -1)"; echo "rustc: $(rustc --version)"; echo "cargo: $(cargo --version)"; echo "blood: $(blood --version)"
  echo "libpng: $(dpkg-query -W -f '${Version}' libpng-dev)"; echo "zlib: $(dpkg-query -W -f '${Version}' zlib1g-dev)"
  echo "crates: $(grep -A1 -E '^name = "(image|png|fdeflate|miniz_oxide|flate2|zlib-rs)"' rust-simple/Cargo.lock | grep -v '^--' | cut -d'"' -f2 | paste -sd' ')"
  echo "paquete image de Blood: $(grep -A3 -i image blood-simple/package.lock | tr -s ' \n' ' ' | cut -c1-200)"
  rm -rf /tmp/ir; (cd blood-rewrite && blood build --release --emit ir -o /tmp/ir >/dev/null 2>&1) && sed -n 's/^cflags: /flags de clang que usa blood build: /p' /tmp/ir/MANIFEST.txt
  for x in blood_simple blood_simple_generic blood_rewrite blood_rewrite_generic c_simple c_simple_v3 rust_simple rust_simple_v3; do echo "instrucciones con ymm en $x: $(llvm-objdump-21 -d --no-show-raw-insn bin/$x | grep -c '%ymm' || true)"; done
} | tee results/versions.txt
