# Desenfoque gaussiano: Blood vs C vs Rust

Benchmark del 29-12-2026. Pregunta: ¿las ganancias que publica Blood vienen del lenguaje, o de reescribir desde cero, hacer menos trabajo y compilar con otros flags?

## Resultado

Mediana de 12 vueltas, en ms, suma de 4 imágenes (16,1 MP). Menos es mejor.

| Ronda | Medida | C | Rust | Blood |
|---|---|--:|--:|--:|
| 1. Como lo haría cualquiera | Kernel | 3337 | **1855** | 7042 |
| | Proceso completo | 10395 | **2572** | 8635 |
| 2. Mismos flags (x86-64-v3) | Kernel | 2801 | **1212** | 7042 |
| | Proceso completo | 10053 | **1825** | 8635 |
| 3. Misma reescritura | Kernel | 191 | **186** | 228 |
| | Proceso completo | 1138 | **1113** | 1190 |

Con el mismo diseño y los mismos flags, C y Rust empatan. Blood queda un 20 % por detrás de C en el kernel y un 5 % en el proceso completo; ese 5 % está dentro del ruido.

Tablas completas (p95, desviación, controles, memoria, binarios): [results/summary.md](results/summary.md).

## Qué explica cada diferencia

- **Reescribir es lo que más pesa.** Con los mismos flags, el kernel de C pasa de 2801 a 191 ms (14,7×), el de Rust de 1212 a 186 (6,5×) y el de Blood de 7042 a 228 (31×). La reescritura usa punto fijo de 16 bits, SIMD explícito, simetría del filtro y una sola fila temporal.
- **Hacer menos trabajo pesa mucho en el PNG.** Bajar zlib a nivel 1 en C reduce el proceso de 10053 a 5005 ms, a cambio de ficheros un 34 % mayores. La reescritura también comprime menos: 12,6 MB frente a 8,8 MB de libpng.
- **Los flags pesan menos de lo que decía la tesis.** AVX2 reduce el kernel un 16 % en C (código simple) y un 35 % en Rust. En Blood reescrito, con SIMD explícito, lo reduce a la mitad (470 → 228 ms). En el bucle simple de Blood la diferencia (6 %) está dentro del ruido.
- **El bucle simple de Blood es lento.** Es 2,5× más lento que el de C con los mismos flags. El mismo bucle en Rust seguro también lo es (2,2×). Quitar la comprobación de desbordamiento en Blood baja de 750 a 631 ms en una imagen. El resto probablemente son las comprobaciones de límites y la vectorización que impiden, pero no lo he aislado.

## Lo que contradice o matiza la tesis

- **La biblioteca PNG de Blood es muy buena.** Lee en 115 ms, frente a 489 de libpng y 285 del crate `image`. Escribe en 1181 ms frente a 6579 de libpng, y sus ficheros son un 11 % menores: ahí no gana por comprimir menos. Es código nuevo con SIMD, así que encaja con «gana la reescritura», pero el mérito es real. Rust escribe más rápido (299 ms) con ficheros un 57 % mayores.
- **En las rondas 1 y 2 Blood no gana a Rust.** No trae desenfoque y hay que escribirlo; Rust usa uno ya optimizado por otros. Esas rondas comparan ecosistemas, no lenguajes.
- **Este benchmark no reproduce ninguna cifra publicada por Blood** (grep, JSON, zlib…). Muestra que el mecanismo existe en este caso; no demuestra que explique aquellas.

## Método

- **Filtro:** gaussiano separable, sigma 5, 31 muestras, borde replicado, cuatro canales RGBA independientes (sin premultiplicar alfa). Son los parámetros que deriva el crate `image` para esa sigma.
- **Imágenes:** 50 PNG sintéticos generados con semilla fija (`scripts/gen_images.py`): 34 de 1080p, 11 de 1440p y 5 de 4K; la mitad con alfa. Imitan fotos (ruido fractal con grano) e interfaces; no son fotos reales.
- **Equivalencia:** las 50 imágenes pasan por todas las variantes. La diferencia máxima es de 1 nivel sobre 255. Las reescrituras de C, Rust y Blood generan PNG idénticos byte a byte ([results/verify.txt](results/verify.txt)).
- **Tiempos:** se cronometran 4 de las 50 imágenes (00, 01, 39 y 46: dos de 1080p, una de 1440p y una de 4K, dos con alfa) para poder repetir. Hay una vuelta de calentamiento y 12 medidas, en orden aleatorio con semilla fija, con el proceso fijado a un núcleo. La salida va a memoria (`/dev/shm`).
- **Kernel:** imagen ya decodificada, con una pasada previa de calentamiento. **Proceso completo:** desde que arranca el programa hasta que termina.
- **Ronda 1:** C `-O3`, Rust `--release`, Blood `--release`. **Ronda 2:** C y Rust con x86-64-v3. **Ronda 3:** reescritura, con v3.
- **Blood es el mismo binario en las rondas 1 y 2.** Por defecto ya compila con `-O3 -march=x86-64-v3`; lo confirman los flags que guarda en su IR (`results/versions.txt`).

## Entorno

Droplet de DigitalOcean, 4 vCPU compartidas (DO-Regular, 2,0 GHz, AVX2), 7,8 GB de RAM, Ubuntu 24.04.5.
Blood 0.0.26 (pre-alpha, `#9278c48e`), Rust 1.101.0, clang 21.1.8, libpng 1.6.43, zlib 1.3, crate `image` 0.25.10. Detalle en [results/versions.txt](results/versions.txt).

## Límites

- **Ruido:** la CPU es compartida. El coeficiente de variación mediano es del 7 % y el máximo del 12 %. No saques conclusiones de diferencias menores del 10 %.
- **Proceso de fondo:** durante la medida un `pgrep` cada 5 s vigilaba el final, sin fijar a núcleo; su efecto debería ser mínimo.
- **libpng y zlib son los paquetes de Ubuntu** en las dos primeras rondas; los flags de la ronda 2 solo afectan al código propio de C.
- **Todos trabajan en RGBA en memoria,** también con imágenes sin alfa. Eso perjudica un poco a C y Rust, que podrían usar tres canales.
- **Reescrituras:** el diseño se escribió primero en C y se portó a Rust y Blood. El kernel de Blood necesitó dos ajustes para no salir perjudicado (de unos 57 a unos 27 ms por imagen de 1080p): recortar las filas para eliminar comprobaciones y empaquetar bytes con `swizzle`. C y Rust no se ajustaron.
- **Seguridad:** el kernel de Blood no usa `unsafe`. El de Rust lo usa para el SIMD y el de C no comprueba nada.
- **Compilación:** los 135 s de Rust incluyen todas las dependencias por defecto del crate `image`. Se midió una sola vez.

## Reproducir

```sh
./run.sh root@HOST   # sincroniza por SSH, ejecuta todo y trae results/
./run.sh             # en la propia máquina Linux x86-64
scripts/control_overflow.sh   # control de desbordamiento, después de compilar
```

Instala paquetes con apt, así que usa una máquina desechable. La medición tarda unos 30 minutos; con preparación, compilación y verificación, bastante más.

## Carpetas

`c/`, `rust-simple/`, `rust-rewrite/`, `blood-simple/`, `blood-rewrite/`: código. `controls/`: control de desbordamiento. `scripts/`: preparación, compilación, verificación, medida e informe. `results/`: datos crudos (CSV y JSON) y resumen.
