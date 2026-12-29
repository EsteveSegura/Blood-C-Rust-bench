# Gaussian blur: Blood vs C vs Rust

Benchmark run on 2026-12-29. Question: do the speedups Blood publishes come from the language, or from rewriting from scratch, doing less work and compiling with different flags?

## Result

Median of 12 rounds, in ms, summed over 4 images (16.1 MP). Lower is better.

| Round | Measurement | C | Rust | Blood |
|---|---|--:|--:|--:|
| 1. As anyone would write it | Kernel | 3337 | **1855** | 7042 |
| | Full process | 10395 | **2572** | 8635 |
| 2. Same flags (x86-64-v3) | Kernel | 2801 | **1212** | 7042 |
| | Full process | 10053 | **1825** | 8635 |
| 3. Same rewrite | Kernel | 191 | **186** | 228 |
| | Full process | 1138 | **1113** | 1190 |

With the same design and the same flags, C and Rust tie. Blood is 20% behind C in the kernel and 5% behind in the full process; that 5% is within the noise.

Full tables (p95, standard deviation, controls, memory, binaries): [results/summary.md](results/summary.md).

## What explains each difference

- **Rewriting matters most.** With the same flags, the C kernel goes from 2801 to 191 ms (14.7×), the Rust one from 1212 to 186 (6.5×) and the Blood one from 7042 to 228 (31×). The rewrite uses 16-bit fixed point, explicit SIMD, filter symmetry and a single temporary row.
- **Doing less work matters a lot for PNG.** Lowering zlib to level 1 in C cuts the process from 10053 to 5005 ms, at the cost of files 34% larger. The rewrite also compresses less: 12.6 MB versus 8.8 MB for libpng.
- **Flags matter less than the thesis claimed.** AVX2 cuts the kernel time by 16% in C (simple code) and by 35% in Rust. In the Blood rewrite, with explicit SIMD, it halves it (470 → 228 ms). In Blood's simple loop the difference (6%) is within the noise.
- **Blood's simple loop is slow.** It is 2.5× slower than the C one with the same flags. The same loop in safe Rust is slow too (2.2×). Removing the overflow check in Blood brings it from 750 down to 631 ms on one image. The rest is probably bounds checks and the vectorization they prevent, but I have not isolated it.

## What contradicts or qualifies the thesis

- **Blood's PNG library is very good.** It reads in 115 ms, versus 489 for libpng and 285 for the `image` crate. It writes in 1181 ms versus 6579 for libpng, and its files are 11% smaller: it does not win there by compressing less. It is new code with SIMD, so it fits "the rewrite wins", but the merit is real. Rust writes faster (299 ms) with files 57% larger.
- **In rounds 1 and 2 Blood does not beat Rust.** It ships no blur, so you have to write one; Rust uses one already optimized by others. Those rounds compare ecosystems, not languages.
- **This benchmark does not reproduce any figure published by Blood** (grep, JSON, zlib…). It shows that the mechanism exists in this case; it does not prove that it explains those figures.

## Method

- **Filter:** separable Gaussian, sigma 5, 31 taps, replicated edges, four independent RGBA channels (alpha not premultiplied). These are the parameters the `image` crate derives for that sigma.
- **Images:** 50 synthetic PNGs generated with a fixed seed (`scripts/gen_images.py`): 34 at 1080p, 11 at 1440p and 5 at 4K; half of them with alpha. They imitate photos (fractal noise with grain) and user interfaces; they are not real photos.
- **Equivalence:** all 50 images go through every variant. The maximum difference is 1 level out of 255. The C, Rust and Blood rewrites produce byte-for-byte identical PNGs ([results/verify.txt](results/verify.txt)).
- **Timing:** 4 of the 50 images are timed (00, 01, 39 and 46: two at 1080p, one at 1440p and one at 4K, two with alpha) so that runs can be repeated. There is one warm-up round and 12 measurements, in random order with a fixed seed, with the process pinned to one core. Output goes to memory (`/dev/shm`).
- **Kernel:** image already decoded, with one prior warm-up pass. **Full process:** from program start to exit.
- **Round 1:** C `-O3`, Rust `--release`, Blood `--release`. **Round 2:** C and Rust with x86-64-v3. **Round 3:** rewrite, with v3.
- **Blood is the same binary in rounds 1 and 2.** It already compiles with `-O3 -march=x86-64-v3` by default; the flags it stores in its IR confirm this (`results/versions.txt`).

## Environment

DigitalOcean droplet, 4 shared vCPUs (DO-Regular, 2.0 GHz, AVX2), 7.8 GB of RAM, Ubuntu 24.04.5.
Blood 0.0.26 (pre-alpha, `#9278c48e`), Rust 1.101.0, clang 21.1.8, libpng 1.6.43, zlib 1.3, `image` crate 0.25.10. Details in [results/versions.txt](results/versions.txt).

## Limitations

- **Noise:** the CPU is shared. The median coefficient of variation is 7% and the maximum is 12%. Do not draw conclusions from differences under 10%.
- **Background process:** during the measurement a `pgrep` every 5 s watched for the end, not pinned to a core; its effect should be minimal.
- **libpng and zlib are the Ubuntu packages** in the first two rounds; the round 2 flags only affect the C code in this repo.
- **Everything works in RGBA in memory,** even for images without alpha. That slightly penalizes C and Rust, which could use three channels.
- **Rewrites:** the design was written in C first and ported to Rust and Blood. The Blood kernel needed two adjustments so as not to be put at a disadvantage (from about 57 to about 27 ms per 1080p image): slicing the rows to eliminate checks and packing bytes with `swizzle`. C and Rust were not tuned.
- **Safety:** the Blood kernel does not use `unsafe`. The Rust one uses it for SIMD and the C one checks nothing.
- **Compilation:** Rust's 135 s include all the default dependencies of the `image` crate. It was measured only once.

## Reproducing

```sh
./run.sh root@HOST   # syncs over SSH, runs everything and brings back results/
./run.sh             # on the Linux x86-64 machine itself
scripts/control_overflow.sh   # overflow control, after building
```

It installs packages with apt, so use a disposable machine. The measurement takes about 30 minutes; with setup, compilation and verification, considerably longer.

## Folders

`c/`, `rust-simple/`, `rust-rewrite/`, `blood-simple/`, `blood-rewrite/`: code. `controls/`: overflow control. `scripts/`: setup, build, verification, measurement and report. `results/`: raw data (CSV and JSON) and summary.
