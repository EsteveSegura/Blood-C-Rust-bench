#!/bin/bash
# Installs the toolchains on Ubuntu 24.04 x64. Idempotent.
set -eux
export DEBIAN_FRONTEND=noninteractive
while fuser /var/lib/dpkg/lock-frontend >/dev/null 2>&1; do sleep 3; done
apt-get update -q
apt-get install -y -q curl git build-essential bc pkg-config time rsync jq python3-numpy python3-pil libpng-dev zlib1g-dev lsb-release wget gnupg
V=${CLANG_V:-21}
command -v clang-$V || { wget -q https://apt.llvm.org/llvm.sh -O /tmp/llvm.sh; bash /tmp/llvm.sh $V; }
command -v $HOME/.cargo/bin/rustc || curl -fsSL https://sh.rustup.rs | sh -s -- -y --profile minimal --default-toolchain ${RUST_V:-1.101.0}
[ -x $HOME/.blood/bin/blood ] || curl -fsSL https://blood-lang.org/install.sh | sh -s -- --version ${BLOOD_V:-0.0.26}
clang-$V --version; $HOME/.cargo/bin/rustc --version; $HOME/.blood/bin/blood --version
