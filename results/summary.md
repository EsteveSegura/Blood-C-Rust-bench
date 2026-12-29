# Resultados

### Ronda 1: como lo haría cualquiera

**Kernel** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + bucle simple, `-O3` | 3337 | 3776 | 247.5 | 7.3% | 1.00× |
| Rust: crate `image`, `--release` | 1855 | 2047 | 143.5 | 7.8% | 0.56× |
| Blood: paquete `image` + bucle simple, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.11× |

**Proceso completo** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + bucle simple, `-O3` | 10395 | 10747 | 319.6 | 3.1% | 1.00× |
| Rust: crate `image`, `--release` | 2572 | 2834 | 173.8 | 6.7% | 0.25× |
| Blood: paquete `image` + bucle simple, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.83× |

### Ronda 2: mismos flags (x86-64-v3)

**Kernel** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: igual, `-O3 -march=x86-64-v3` | 2801 | 3070 | 138.2 | 4.9% | 1.00× |
| Rust: igual, `target-cpu=x86-64-v3` | 1212 | 1400 | 147.5 | 12.2% | 0.43× |
| Blood: paquete `image` + bucle simple, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.51× |

**Proceso completo** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: igual, `-O3 -march=x86-64-v3` | 10053 | 10404 | 425.6 | 4.3% | 1.00× |
| Rust: igual, `target-cpu=x86-64-v3` | 1825 | 2144 | 179.1 | 9.6% | 0.18× |
| Blood: paquete `image` + bucle simple, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.86× |

### Ronda 3: misma reescritura

**Kernel** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C reescrito |
|---|--:|--:|--:|--:|--:|
| C reescrito, v3 | 191 | 225 | 18.8 | 9.7% | 1.00× |
| Rust reescrito, v3 | 186 | 211 | 17.0 | 8.9% | 0.98× |
| Blood reescrito (v3 por defecto) | 228 | 261 | 19.8 | 8.5% | 1.20× |

**Proceso completo** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C reescrito |
|---|--:|--:|--:|--:|--:|
| C reescrito, v3 | 1138 | 1244 | 55.8 | 4.8% | 1.00× |
| Rust reescrito, v3 | 1113 | 1268 | 81.1 | 7.1% | 0.98× |
| Blood reescrito (v3 por defecto) | 1190 | 1301 | 74.2 | 6.2% | 1.05× |

### Controles

**Kernel** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: libpng + bucle simple, `-O3` | 3337 | 3776 | 247.5 | 7.3% | 1.00× |
| C: igual, `-O3 -march=x86-64-v3` | 2801 | 3070 | 138.2 | 4.9% | 0.84× |
| Rust, bucle simple propio, genérico | 6128 | 6603 | 359.6 | 5.9% | 1.84× |
| Rust, bucle simple propio, v3 | 6247 | 6557 | 489.4 | 8.2% | 1.87× |
| Blood: igual, `BLOOD_CPU=generic` | 7450 | 8216 | 590.5 | 8.0% | 2.23× |
| Blood: paquete `image` + bucle simple, `--release` | 7042 | 7598 | 398.1 | 5.6% | 2.11× |
| Blood reescrito, `BLOOD_CPU=generic` | 470 | 508 | 33.4 | 7.2% | 0.14× |
| Blood reescrito (v3 por defecto) | 228 | 261 | 19.8 | 8.5% | 0.07× |

**Proceso completo** (ms, suma de las 4 imágenes; menos es mejor)

| Variante | Mediana | p95 | Desv. | CV | vs C |
|---|--:|--:|--:|--:|--:|
| C: igual, `-O3 -march=x86-64-v3` | 10053 | 10404 | 425.6 | 4.3% | 1.00× |
| C ronda 2 con zlib nivel 1 | 5005 | 5474 | 334.7 | 6.7% | 0.50× |
| Blood: igual, `BLOOD_CPU=generic` | 8973 | 9486 | 437.4 | 4.9% | 0.89× |
| Blood: paquete `image` + bucle simple, `--release` | 8635 | 9670 | 641.7 | 7.4% | 0.86× |
| Blood reescrito, `BLOOD_CPU=generic` | 1465 | 1627 | 111.0 | 7.5% | 0.15× |
| Blood reescrito (v3 por defecto) | 1190 | 1301 | 74.2 | 6.2% | 0.12× |

### Desglose del proceso completo (mediana, ms) y tamaño de salida

| Variante | Leer PNG | Blur | Escribir PNG | PNG generados |
|---|--:|--:|--:|--:|
| Blood reescrito, `BLOOD_CPU=generic` | 533 | 487 | 433 | 12.6 MB |
| Rust: igual, `target-cpu=x86-64-v3` | 285 | 1214 | 299 | 12.3 MB |
| Blood: paquete `image` + bucle simple, `--release` | 115 | 7267 | 1181 | 7.9 MB |
| Blood reescrito (v3 por defecto) | 502 | 272 | 407 | 12.6 MB |
| C: igual, `-O3 -march=x86-64-v3` | 489 | 2960 | 6579 | 8.8 MB |
| Blood: igual, `BLOOD_CPU=generic` | 154 | 7388 | 1384 | 7.9 MB |
| Rust: crate `image`, `--release` | 318 | 1916 | 332 | 12.3 MB |
| C ronda 2 con zlib nivel 1 | 478 | 2817 | 1693 | 11.8 MB |
| C reescrito, v3 | 515 | 236 | 387 | 12.6 MB |
| C: libpng + bucle simple, `-O3` | 483 | 3417 | 6472 | 8.8 MB |
| Rust reescrito, v3 | 496 | 216 | 386 | 12.6 MB |

### Binario, compilación y memoria

| Variante | Binario (strip) | Compilación limpia | RSS máx. |
|---|--:|--:|--:|
| C: libpng + bucle simple, `-O3` | 19 KiB | 0.4 s | 192 MB |
| C: igual, `-O3 -march=x86-64-v3` | 23 KiB | 0.5 s | 192 MB |
| C reescrito, v3 | 38 KiB | 2.2 s | 100 MB |
| Rust: crate `image`, `--release` | 7234 KiB | 135.7 s | 92 MB |
| Rust: igual, `target-cpu=x86-64-v3` | 7540 KiB | 134.6 s | 92 MB |
| Rust reescrito, v3 | 397 KiB | 2.1 s | 109 MB |
| Blood: paquete `image` + bucle simple, `--release` | 678 KiB | 13.7 s | 210 MB |
| Blood: igual, `BLOOD_CPU=generic` | 728 KiB | 24.3 s | 210 MB |
| Blood reescrito (v3 por defecto) | 266 KiB | 3.1 s | 108 MB |
| Blood reescrito, `BLOOD_CPU=generic` | 267 KiB | 8.5 s | 108 MB |

Ruido: 12 vueltas; CV mediano 7.3%, máximo 12.2%; tiempo robado por el hipervisor (steal), mediana 0.41%, máximo 3.83%.
