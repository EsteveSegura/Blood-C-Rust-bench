// C "como lo haría cualquiera": libpng + gaussiano separable de libro en float.
#include "common.h"
#include <math.h>
#include <png.h>

Image png_read(const char *path) {
  FILE *f = fopen(path, "rb"); if (!f) die(path);
  png_structp p = png_create_read_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
  png_infop info = png_create_info_struct(p);
  if (setjmp(png_jmpbuf(p))) die("libpng read");
  png_init_io(p, f);
  png_read_info(p, info);
  Image im = { png_get_image_width(p, info), png_get_image_height(p, info), png_get_color_type(p, info) & PNG_COLOR_MASK_ALPHA, 0 };
  png_set_expand(p); png_set_strip_16(p); png_set_gray_to_rgb(p);
  if (!im.alpha) png_set_filler(p, 0xff, PNG_FILLER_AFTER);
  png_read_update_info(p, info);
  im.px = xmalloc((size_t)im.w * im.h * 4);
  png_bytep *rows = xmalloc(im.h * sizeof *rows);
  for (uint32_t y = 0; y < im.h; y++) rows[y] = im.px + (size_t)y * im.w * 4;
  png_read_image(p, rows);
  png_read_end(p, 0);
  free(rows); png_destroy_read_struct(&p, &info, 0); fclose(f);
  return im;
}

void png_save(const char *path, const Image *im) {
  FILE *f = fopen(path, "wb"); if (!f) die(path);
  png_structp p = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
  png_infop info = png_create_info_struct(p);
  if (setjmp(png_jmpbuf(p))) die("libpng write");
  png_init_io(p, f);
  // Control opcional: PNG_LEVEL=1 baja el esfuerzo de zlib. Sin ella, los valores por defecto.
  const char *lv = getenv("PNG_LEVEL"); if (lv) png_set_compression_level(p, atoi(lv));
  png_set_IHDR(p, info, im->w, im->h, 8, im->alpha ? PNG_COLOR_TYPE_RGBA : PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
  png_write_info(p, info);
  if (!im->alpha) png_set_filler(p, 0, PNG_FILLER_AFTER);
  for (uint32_t y = 0; y < im->h; y++) png_write_row(p, im->px + (size_t)y * im->w * 4);
  png_write_end(p, info);
  png_destroy_write_struct(&p, &info); fclose(f);
}

static int clampi(int v, int hi) { return v < 0 ? 0 : v > hi ? hi : v; }

uint8_t *blur(const uint8_t *src, uint32_t w, uint32_t h, uint8_t *reuse) {
  free(reuse);
  float k[2 * RADIUS + 1], sum = 0;
  for (int i = -RADIUS; i <= RADIUS; i++) sum += k[i + RADIUS] = expf(-(i * i) / (2 * SIGMA * SIGMA));
  for (int i = 0; i <= 2 * RADIUS; i++) k[i] /= sum;

  float *tmp = xmalloc((size_t)w * h * 4 * sizeof *tmp);
  uint8_t *dst = xmalloc((size_t)w * h * 4);
  for (uint32_t y = 0; y < h; y++)
    for (uint32_t x = 0; x < w; x++) {
      float acc[4] = {0};
      for (int i = -RADIUS; i <= RADIUS; i++) {
        const uint8_t *p = src + ((size_t)y * w + clampi((int)x + i, w - 1)) * 4;
        for (int c = 0; c < 4; c++) acc[c] += k[i + RADIUS] * p[c];
      }
      for (int c = 0; c < 4; c++) tmp[((size_t)y * w + x) * 4 + c] = acc[c];
    }
  for (uint32_t y = 0; y < h; y++)
    for (uint32_t x = 0; x < w; x++) {
      float acc[4] = {0};
      for (int i = -RADIUS; i <= RADIUS; i++) {
        const float *p = tmp + ((size_t)clampi((int)y + i, h - 1) * w + x) * 4;
        for (int c = 0; c < 4; c++) acc[c] += k[i + RADIUS] * p[c];
      }
      for (int c = 0; c < 4; c++) dst[((size_t)y * w + x) * 4 + c] = (uint8_t)(acc[c] + 0.5f);
    }
  free(tmp);
  return dst;
}
