// CLI y cronometraje compartidos por las dos versiones C.
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define SIGMA 5.0
#define RADIUS 15 /* 31 taps: lo que calcula el crate `image` para sigma=5 */
typedef struct { uint32_t w, h; int alpha; uint8_t *px; } Image; // siempre RGBA8 en memoria
static inline uint64_t now_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000000000ull + t.tv_nsec; }
static inline void die(const char *m) { fprintf(stderr, "error: %s\n", m); exit(1); }
static inline void *xmalloc(size_t n) { void *p = malloc(n ? n : 1); if (!p) die("malloc"); return p; }

Image png_read(const char *path);
void png_save(const char *path, const Image *im);
uint8_t *blur(const uint8_t *src, uint32_t w, uint32_t h, uint8_t *reuse); // reuse: buffer previo o NULL

// full OUTDIR a.png b.png ...   -> "full,<fichero>,<ns decode>,<ns blur>,<ns encode>"
// kernel N a.png b.png ...      -> "kernel,<fichero>,<rep>,<ns>"
int main(int argc, char **argv) {
  if (argc < 4) die("uso: full OUTDIR png... | kernel N png...");
  int full = !strcmp(argv[1], "full");
  for (int i = 3; i < argc; i++) {
    const char *base = strrchr(argv[i], '/'); base = base ? base + 1 : argv[i];
    uint64_t t0 = now_ns();
    Image im = png_read(argv[i]);
    uint64_t t1 = now_ns();
    if (full) {
      uint8_t *out = blur(im.px, im.w, im.h, NULL);
      uint64_t t2 = now_ns();
      char path[4096]; snprintf(path, sizeof path, "%s/%s", argv[2], base);
      Image o = { im.w, im.h, im.alpha, out };
      png_save(path, &o);
      uint64_t t3 = now_ns();
      printf("full,%s,%llu,%llu,%llu\n", base, (unsigned long long)(t1 - t0), (unsigned long long)(t2 - t1), (unsigned long long)(t3 - t2));
      free(out);
    } else {
      uint8_t *out = NULL;
      for (int r = -1; r < atoi(argv[2]); r++) { // r = -1: calentamiento
        uint64_t a = now_ns();
        out = blur(im.px, im.w, im.h, out);
        uint64_t b = now_ns();
        if (r >= 0) printf("kernel,%s,%d,%llu\n", base, r, (unsigned long long)(b - a));
      }
      free(out);
    }
    free(im.px);
  }
}
