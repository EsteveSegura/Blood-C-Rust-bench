# Results

### Round 1: the way anyone would write it

**Kernel** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + simple loop, `-O3` | 3337 | 3776 | 247.5 | 7.3% | 1.00× |
| Rust: `image` crate, `--release` | 1855 | 2047 | 143.5 | 7.8% | 0.56× |
| Blood: `image` package + simple loop, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.11× |

**Full process** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + simple loop, `-O3` | 10395 | 10747 | 319.6 | 3.1% | 1.00× |
| Rust: `image` crate, `--release` | 2572 | 2834 | 173.8 | 6.7% | 0.25× |
| Blood: `image` package + simple loop, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.83× |

### Round 2: same flags (x86-64-v3)

**Kernel** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: same, `-O3 -march=x86-64-v3` | 2801 | 3070 | 138.2 | 4.9% | 1.00× |
| Rust: same, `target-cpu=x86-64-v3` | 1212 | 1400 | 147.5 | 12.2% | 0.43× |
| Blood: `image` package + simple loop, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.51× |

**Full process** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: same, `-O3 -march=x86-64-v3` | 10053 | 10404 | 425.6 | 4.3% | 1.00× |
| Rust: same, `target-cpu=x86-64-v3` | 1825 | 2144 | 179.1 | 9.6% | 0.18× |
| Blood: `image` package + simple loop, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.86× |

### Round 3: same rewrite

**Kernel** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C rewrite |
|---|--:|--:|--:|--:|--:|
| C rewrite, v3 | 191 | 225 | 18.8 | 9.7% | 1.00× |
| Rust rewrite, v3 | 186 | 211 | 17.0 | 8.9% | 0.98× |
| Blood rewrite (v3 by default) | 228 | 261 | 19.8 | 8.5% | 1.20× |

**Full process** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C rewrite |
|---|--:|--:|--:|--:|--:|
| C rewrite, v3 | 1138 | 1244 | 55.8 | 4.8% | 1.00× |
| Rust rewrite, v3 | 1113 | 1268 | 81.1 | 7.1% | 0.98× |
| Blood rewrite (v3 by default) | 1190 | 1301 | 74.2 | 6.2% | 1.05× |

### Controls

**Kernel** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + simple loop, `-O3` | 3337 | 3776 | 247.5 | 7.3% | 1.00× |
| C: same, `-O3 -march=x86-64-v3` | 2801 | 3070 | 138.2 | 4.9% | 0.84× |
| Rust, own simple loop, generic | 6128 | 6603 | 359.6 | 5.9% | 1.84× |
| Rust, own simple loop, v3 | 6247 | 6557 | 489.4 | 8.2% | 1.87× |
| Blood: same, `BLOOD_CPU=generic` | 7450 | 8216 | 590.5 | 8.0% | 2.23× |
| Blood: `image` package + simple loop, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.11× |
| Blood rewrite, `BLOOD_CPU=generic` | 470 | 508 | 33.4 | 7.2% | 0.14× |
| Blood rewrite (v3 by default) | 228 | 261 | 19.8 | 8.5% | 0.07× |

**Full process** (ms, sum of the 4 images; lower is better)

| Variant | Median | p95 | Std. dev. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: same, `-O3 -march=x86-64-v3` | 10053 | 10404 | 425.6 | 4.3% | 1.00× |
| C round 2 with zlib level 1 | 5005 | 5474 | 334.7 | 6.7% | 0.50× |
| Blood: same, `BLOOD_CPU=generic` | 8973 | 9486 | 437.4 | 4.9% | 0.89× |
| Blood: `image` package + simple loop, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.86× |
| Blood rewrite, `BLOOD_CPU=generic` | 1465 | 1627 | 111.0 | 7.5% | 0.15× |
| Blood rewrite (v3 by default) | 1190 | 1301 | 74.2 | 6.2% | 0.12× |

### Full process breakdown (median, ms) and output size

| Variant | Read PNG | Blur | Write PNG | Generated PNGs |
|---|--:|--:|--:|--:|
| Blood rewrite, `BLOOD_CPU=generic` | 533 | 487 | 433 | 12.6 MB |
| Rust: same, `target-cpu=x86-64-v3` | 285 | 1214 | 299 | 12.3 MB |
| Blood: `image` package + simple loop, `--release` | 115 | 7267 | 1181 | 7.9 MB |
| Blood rewrite (v3 by default) | 502 | 272 | 407 | 12.6 MB |
| C: same, `-O3 -march=x86-64-v3` | 489 | 2960 | 6579 | 8.8 MB |
| Blood: same, `BLOOD_CPU=generic` | 154 | 7388 | 1384 | 7.9 MB |
| Rust: `image` crate, `--release` | 318 | 1916 | 332 | 12.3 MB |
| C round 2 with zlib level 1 | 478 | 2817 | 1693 | 11.8 MB |
| C rewrite, v3 | 515 | 236 | 387 | 12.6 MB |
| C: libpng + simple loop, `-O3` | 483 | 3417 | 6472 | 8.8 MB |
| Rust rewrite, v3 | 496 | 216 | 386 | 12.6 MB |

### Binary, build and memory

| Variant | Binary (stripped) | Clean build | Max RSS |
|---|--:|--:|--:|
| C: libpng + simple loop, `-O3` | 19 KiB | 0.4 s | 192 MB |
| C: same, `-O3 -march=x86-64-v3` | 23 KiB | 0.5 s | 192 MB |
| C rewrite, v3 | 38 KiB | 2.2 s | 100 MB |
| Rust: `image` crate, `--release` | 7234 KiB | 135.7 s | 92 MB |
| Rust: same, `target-cpu=x86-64-v3` | 7540 KiB | 134.6 s | 92 MB |
| Rust rewrite, v3 | 397 KiB | 2.1 s | 109 MB |
| Blood: `image` package + simple loop, `--release` | 678 KiB | 13.7 s | 210 MB |
| Blood: same, `BLOOD_CPU=generic` | 728 KiB | 24.3 s | 210 MB |
| Blood rewrite (v3 by default) | 266 KiB | 3.1 s | 108 MB |
| Blood rewrite, `BLOOD_CPU=generic` | 267 KiB | 8.5 s | 108 MB |

Noise: 12 rounds; median CV 7.3%, maximum 12.2%; time stolen by the hypervisor (steal), median 0.41%, maximum 3.83%.
