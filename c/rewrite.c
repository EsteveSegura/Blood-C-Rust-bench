// C "reescrito": sin librerías. Mismo diseño, constantes y orden de operaciones que
// blood/rewrite.blood y rust-rewrite/src/main.rs; los tres generan PNG idénticos byte a byte.
#include "common.h"
#include <immintrin.h>
#include <math.h>

static inline uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static inline void put_be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static inline uint64_t le64(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
static inline uint32_t le32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }

// ---------- CRC-32 (slicing-by-8) y Adler-32 ----------
static uint32_t crc_t[8][256];
static void crc_init(void) {
  for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1; crc_t[0][i] = c; }
  for (int t = 1; t < 8; t++) for (int i = 0; i < 256; i++) crc_t[t][i] = crc_t[t - 1][i] >> 8 ^ crc_t[0][crc_t[t - 1][i] & 255];
}
static uint32_t crc32(const uint8_t *p, size_t n) {
  uint32_t c = ~0u;
  size_t i = 0;
  for (; i + 8 <= n; i += 8) {
    uint32_t a = le32(p + i) ^ c, b = le32(p + i + 4);
    c = crc_t[7][a & 255] ^ crc_t[6][a >> 8 & 255] ^ crc_t[5][a >> 16 & 255] ^ crc_t[4][a >> 24]
      ^ crc_t[3][b & 255] ^ crc_t[2][b >> 8 & 255] ^ crc_t[1][b >> 16 & 255] ^ crc_t[0][b >> 24];
  }
  for (; i < n; i++) c = crc_t[0][(c ^ p[i]) & 255] ^ c >> 8;
  return ~c;
}
static uint32_t adler32(const uint8_t *p, size_t n) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < n;) {
    size_t end = i + 5552 < n ? i + 5552 : n;
    for (; i < end; i++) { a += p[i]; b += a; }
    a %= 65521; b %= 65521;
  }
  return b << 16 | a;
}

// ---------- Inflate ----------
#define FAST 11
typedef struct { uint16_t fast[1 << FAST]; uint16_t count[16]; uint16_t sym[288]; } Dec; // fast: sym<<4 | len, 0 = código largo
static uint32_t rev(uint32_t v, int n) { uint32_t r = 0; for (int i = 0; i < n; i++) { r = r << 1 | (v & 1); v >>= 1; } return r; }
static void dec_build(Dec *d, const uint8_t *len, int n) {
  uint16_t next[16], off[16];
  memset(d->fast, 0, sizeof d->fast); memset(d->count, 0, sizeof d->count);
  for (int i = 0; i < n; i++) d->count[len[i]]++;
  d->count[0] = 0;
  uint32_t code = 0, o = 0; next[0] = off[0] = 0;
  for (int l = 1; l < 16; l++) { code = (code + d->count[l - 1]) << 1; next[l] = code; off[l] = o; o += d->count[l]; }
  for (int i = 0; i < n; i++) {
    int l = len[i]; if (!l) continue;
    d->sym[off[l]++] = i;
    uint32_t c = next[l]++;
    if (l <= FAST) for (uint32_t r = rev(c, l); r < 1 << FAST; r += 1u << l) d->fast[r] = i << 4 | l;
  }
}
typedef struct { const uint8_t *in; size_t pos, end; uint64_t buf; uint32_t cnt; } Bits; // `in` lleva 16 bytes de relleno
static inline void refill(Bits *b) {
  if (b->pos > b->end + 8) die("inflate: fin inesperado");
  b->buf |= le64(b->in + b->pos) << b->cnt; b->pos += (63 - b->cnt) >> 3; b->cnt |= 56;
}
static inline uint32_t take(Bits *b, uint32_t n) { uint32_t v = b->buf & ((1ull << n) - 1); b->buf >>= n; b->cnt -= n; return v; }
static inline uint32_t dec_sym(const Dec *d, Bits *b) {
  uint32_t e = d->fast[b->buf & ((1 << FAST) - 1)];
  if (e) { b->buf >>= e & 15; b->cnt -= e & 15; return e >> 4; }
  uint32_t code = 0, first = 0, idx = 0;
  for (int l = 1; l < 16; l++) {
    code |= take(b, 1);
    uint32_t c = d->count[l];
    if (code < first + c) return d->sym[idx + code - first];
    idx += c; first = (first + c) << 1; code <<= 1;
  }
  die("inflate: código inválido"); return 0;
}
static const uint16_t LB[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t LX[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DB[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t DX[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
static const uint8_t ORD[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};

static void inflate_zlib(const uint8_t *in, size_t n, uint8_t *out, size_t cap) {
  static Dec lit, dst;
  Bits b = { in, 2, n, 0, 0 };
  size_t o = 0;
  for (int last = 0; !last;) {
    refill(&b);
    last = take(&b, 1);
    uint32_t type = take(&b, 2);
    if (type == 0) {
      take(&b, b.cnt & 7);
      size_t p = b.pos - (b.cnt >> 3); b.buf = 0; b.cnt = 0;
      size_t len = in[p] | in[p + 1] << 8; p += 4;
      if (p + len > n || o + len > cap) die("inflate: bloque stored");
      memcpy(out + o, in + p, len); o += len; b.pos = p + len;
      continue;
    }
    if (type == 3) die("inflate: tipo");
    uint8_t len[320] = {0};
    if (type == 1) {
      for (int i = 0; i < 288; i++) len[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      dec_build(&lit, len, 288);
      memset(len, 5, 30); dec_build(&dst, len, 30);
    } else {
      uint32_t hl = take(&b, 5) + 257, hd = take(&b, 5) + 1, hc = take(&b, 4) + 4;
      for (uint32_t i = 0; i < hc; i++) { refill(&b); len[ORD[i]] = take(&b, 3); }
      dec_build(&lit, len, 19);
      memset(len, 0, 19);
      for (uint32_t i = 0; i < hl + hd;) {
        refill(&b);
        uint32_t s = dec_sym(&lit, &b), v = 0, r = 1;
        if (s < 16) v = s;
        else if (s == 16) { if (!i) die("inflate: repetición"); v = len[i - 1]; r = 3 + take(&b, 2); }
        else if (s == 17) r = 3 + take(&b, 3);
        else r = 11 + take(&b, 7);
        if (i + r > hl + hd) die("inflate: longitudes");
        while (r--) len[i++] = v;
      }
      dec_build(&dst, len + hl, hd);
      dec_build(&lit, len, hl);
    }
    for (;;) {
      refill(&b);
      uint32_t s = dec_sym(&lit, &b);
      while (s < 256 && b.cnt >= 30) { if (o >= cap) die("inflate: salida"); out[o++] = s; s = dec_sym(&lit, &b); }
      if (s < 256) { if (o >= cap) die("inflate: salida"); out[o++] = s; continue; }
      if (s == 256) break;
      s -= 257; if (s > 28) die("inflate: longitud");
      refill(&b);
      uint32_t l = LB[s] + take(&b, LX[s]);
      uint32_t ds = dec_sym(&dst, &b); if (ds > 29) die("inflate: distancia");
      size_t d = DB[ds] + take(&b, DX[ds]);
      if (d > o || o + l > cap) die("inflate: rango");
      if (d >= 8 && o + l + 8 <= cap) {
        for (uint32_t i = 0; i < l; i += 8) memcpy(out + o + i, out + o - d + i, 8);
        o += l;
      } else for (; l; l--, o++) out[o] = out[o - d];
    }
  }
  size_t tail = b.pos - (b.cnt >> 3);
  if (o != cap || tail + 4 > n || be32(in + tail) != adler32(out, cap)) die("inflate: adler");
}

// ---------- Decodificador PNG (8 bits, RGB/RGBA, sin entrelazado) ----------
static void unfilter(uint8_t f, uint8_t *cur, const uint8_t *up, size_t n, size_t bpp) {
  switch (f) {
    case 0: return;
    case 1: for (size_t i = bpp; i < n; i++) cur[i] += cur[i - bpp]; return;
    case 2: {
      size_t i = 0;
      for (; i + 32 <= n; i += 32) _mm256_storeu_si256((void *)(cur + i), _mm256_add_epi8(_mm256_loadu_si256((void *)(cur + i)), _mm256_loadu_si256((void *)(up + i))));
      for (; i < n; i++) cur[i] += up[i];
      return;
    }
    case 3:
      for (size_t i = 0; i < bpp; i++) cur[i] += up[i] >> 1;
      for (size_t i = bpp; i < n; i++) cur[i] += (cur[i - bpp] + up[i]) >> 1;
      return;
    case 4:
      for (size_t i = 0; i < bpp; i++) cur[i] += up[i];
      for (size_t i = bpp; i < n; i++) {
        int a = cur[i - bpp], b = up[i], c = up[i - bpp];
        int pa = abs(b - c), pb = abs(a - c), pc = abs(a + b - 2 * c);
        cur[i] += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
      }
      return;
    default: die("png: filtro");
  }
}

static uint8_t *read_file(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb"); if (!f) die(path);
  fseek(f, 0, SEEK_END); *n = ftell(f); rewind(f);
  uint8_t *b = xmalloc(*n); if (fread(b, 1, *n, f) != *n) die("lectura"); fclose(f); return b;
}

Image png_read(const char *path) {
  if (!crc_t[0][1]) crc_init();
  size_t n; uint8_t *file = read_file(path, &n), *idat = xmalloc(n + 16);
  if (n < 33 || memcmp(file, "\x89PNG\r\n\x1a\n", 8)) die("png: firma");
  Image im = { be32(file + 16), be32(file + 20), file[25] == 6, 0 };
  if (file[24] != 8 || (file[25] != 2 && file[25] != 6) || file[28]) die("png: formato no soportado");
  size_t zn = 0;
  for (size_t p = 8; p + 12 <= n;) {
    size_t len = be32(file + p); if (p + 12 + len > n) die("png: chunk");
    if (crc32(file + p + 4, len + 4) != be32(file + p + 8 + len)) die("png: crc");
    if (!memcmp(file + p + 4, "IDAT", 4)) { memcpy(idat + zn, file + p + 8, len); zn += len; }
    p += 12 + len;
  }
  memset(idat + zn, 0, 16);
  size_t bpp = im.alpha ? 4 : 3, row = im.w * bpp, stride = row + 1;
  uint8_t *raw = xmalloc(stride * im.h), *zero = calloc(row, 1);
  inflate_zlib(idat, zn, raw, stride * im.h);
  im.px = xmalloc((size_t)im.w * im.h * 4);
  const uint8_t *up = zero;
  for (size_t y = 0; y < im.h; y++) {
    uint8_t *cur = raw + y * stride + 1, *d = im.px + y * im.w * 4;
    unfilter(cur[-1], cur, up, row, bpp);
    if (im.alpha) memcpy(d, cur, row);
    else for (size_t x = 0; x < im.w; x++) { d[x * 4] = cur[x * 3]; d[x * 4 + 1] = cur[x * 3 + 1]; d[x * 4 + 2] = cur[x * 3 + 2]; d[x * 4 + 3] = 255; }
    up = cur;
  }
  free(file); free(idat); free(raw); free(zero);
  return im;
}

// ---------- Deflate: LZ77 voraz de una sonda + Huffman dinámico ----------
#define BLOCK 65536
static int cmp_u32(const void *a, const void *b) { uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b; return (x > y) - (x < y); }
static void huff(const uint32_t *freq, int n, int max, uint8_t *len, uint16_t *code) {
  uint32_t key[288], w[576], parent[576], count[33] = {0}; int m = 0;
  memset(len, 0, n);
  for (int i = 0; i < n; i++) if (freq[i]) key[m++] = freq[i] << 9 | i;
  if (m == 0) { len[0] = 1; count[1] = 1; }
  else if (m == 1) { len[key[0] & 511] = 1; count[1] = 1; }
  else {
    qsort(key, m, sizeof *key, cmp_u32);
    for (int i = 0; i < m; i++) w[i] = key[i] >> 9;
    int leaf = 0, node = m, end = m;
    for (; end < 2 * m - 1; end++) {
      uint32_t s = 0;
      for (int k = 0; k < 2; k++) {
        int pick = leaf < m && (node >= end || w[leaf] <= w[node]) ? leaf++ : node++;
        s += w[pick]; parent[pick] = end;
      }
      w[end] = s;
    }
    uint32_t *depth = w; depth[2 * m - 2] = 0; // reutiliza w como profundidad
    for (int i = 2 * m - 3; i >= 0; i--) { depth[i] = depth[parent[i]] + 1; if (i < m) count[depth[i] > (uint32_t)max ? max : depth[i]]++; }
    uint32_t total = 0;
    for (int l = 1; l <= max; l++) total += count[l] << (max - l);
    for (; total > 1u << max; total--) {
      count[max]--;
      for (int l = max - 1; l > 0; l--) if (count[l]) { count[l]--; count[l + 1] += 2; break; }
    }
    for (int l = max, i = 0; l > 0; l--) for (uint32_t c = 0; c < count[l]; c++) len[key[i++] & 511] = l;
  }
  uint32_t next[17], c = 0; count[0] = 0;
  for (int l = 1; l <= max; l++) { c = (c + count[l - 1]) << 1; next[l] = c; }
  for (int i = 0; i < n; i++) if (len[i]) code[i] = rev(next[len[i]]++, len[i]);
}

typedef struct { uint8_t *out; size_t pos; uint64_t acc; uint32_t cnt; } Wr;
static inline void put(Wr *w, uint64_t v, uint32_t n) { w->acc |= v << w->cnt; w->cnt += n; }
static inline void flush(Wr *w) { memcpy(w->out + w->pos, &w->acc, 8); w->pos += w->cnt >> 3; w->acc >>= w->cnt & 56; w->cnt &= 7; }
static inline uint32_t log2u(uint32_t v) { return 31 - __builtin_clz(v); }
static inline uint32_t len_code(uint32_t l) { // l = longitud - 3
  if (l < 8) return 257 + l;
  if (l == 255) return 285;
  uint32_t k = log2u(l); return 253 + k * 4 + (l >> (k - 2) & 3);
}
static inline uint32_t len_extra(uint32_t l) { return l < 8 || l == 255 ? 0 : log2u(l) - 2; }
static inline uint32_t dist_code(uint32_t d) { if (d < 4) return d; uint32_t k = log2u(d); return 2 * k + (d >> (k - 1) & 1); } // d = distancia - 1
static inline uint32_t dist_extra(uint32_t d) { return d < 4 ? 0 : log2u(d) - 1; }

static void write_block(Wr *w, const uint32_t *tok, size_t n, int last) {
  uint32_t lf[286] = {0}, df[30] = {0}, cf[19] = {0};
  uint8_t ll[286], dl[30], cl[19]; uint16_t lc[286], dc[30], cc[19];
  for (size_t i = 0; i < n; i++) {
    uint32_t t = tok[i];
    if (t < 256) lf[t]++; else { lf[len_code(t >> 16 & 255)]++; df[dist_code(t & 32767)]++; }
  }
  lf[256] = 1;
  huff(lf, 286, 15, ll, lc); huff(df, 30, 15, dl, dc);
  int hl = 286, hd = 30;
  while (hl > 257 && !ll[hl - 1]) hl--;
  while (hd > 1 && !dl[hd - 1]) hd--;
  uint8_t all[316]; memcpy(all, ll, hl); memcpy(all + hl, dl, hd);
  uint16_t rle[316]; int m = 0; // símbolo | extra << 8
  for (int i = 0, tot = hl + hd; i < tot;) {
    int v = all[i], r = 1;
    while (i + r < tot && all[i + r] == v) r++;
    i += r;
    if (v == 0) {
      while (r >= 11) { int k = r > 138 ? 138 : r; rle[m++] = 18 | (k - 11) << 8; r -= k; }
      if (r >= 3) { rle[m++] = 17 | (r - 3) << 8; r = 0; }
    } else {
      rle[m++] = v; r--;
      while (r >= 3) { int k = r > 6 ? 6 : r; rle[m++] = 16 | (k - 3) << 8; r -= k; }
    }
    while (r-- > 0) rle[m++] = v;
  }
  for (int i = 0; i < m; i++) cf[rle[i] & 255]++;
  huff(cf, 19, 7, cl, cc);
  int hc = 19; while (hc > 4 && !cl[ORD[hc - 1]]) hc--;
  put(w, last | 2 << 1, 3); put(w, hl - 257, 5); put(w, hd - 1, 5); put(w, hc - 4, 4); flush(w);
  for (int i = 0; i < hc; i++) { put(w, cl[ORD[i]], 3); flush(w); }
  for (int i = 0; i < m; i++) {
    int s = rle[i] & 255; put(w, cc[s], cl[s]);
    put(w, rle[i] >> 8, s < 16 ? 0 : s == 16 ? 2 : s == 17 ? 3 : 7); flush(w);
  }
  for (size_t i = 0; i < n; i++) {
    uint32_t t = tok[i];
    if (t < 256) put(w, lc[t], ll[t]);
    else {
      uint32_t l = t >> 16 & 255, d = t & 32767, c = len_code(l), x = len_extra(l), e = dist_code(d), y = dist_extra(d);
      put(w, lc[c], ll[c]); put(w, l & ((1u << x) - 1), x);
      put(w, dc[e], dl[e]); put(w, d & ((1u << y) - 1), y);
    }
    flush(w);
  }
  put(w, lc[256], ll[256]); flush(w);
}

static size_t deflate_zlib(const uint8_t *in, size_t n, uint8_t *out) {
  uint32_t *head = calloc(1 << 15, 4), *tok = xmalloc(BLOCK * 4); size_t nt = 0;
  Wr w = { out, 2, 0, 0 }; out[0] = 0x78; out[1] = 0x01;
  size_t i = 0, miss = 0;
  while (i < n) {
    size_t len = 0, dist = 0;
    if (i + 8 <= n) {
      uint32_t v = le32(in + i), h = v * 0x9E3779B1u >> 17, cand = head[h];
      head[h] = i + 1;
      if (cand && i - (cand - 1) <= 32768 && le32(in + cand - 1) == v) {
        size_t c = cand - 1, max = n - i < 258 ? n - i : 258; len = 4; dist = i - c;
        while (len + 8 <= max) {
          uint64_t x = le64(in + i + len) ^ le64(in + c + len);
          if (x) { len += __builtin_ctzll(x) >> 3; goto done; }
          len += 8;
        }
        while (len < max && in[i + len] == in[c + len]) len++;
      }
    }
  done:
    if (len) {
      tok[nt++] = 1u << 31 | (uint32_t)(len - 3) << 16 | (uint32_t)(dist - 1); i += len; miss = 0;
      if (nt == BLOCK) { write_block(&w, tok, nt, 0); nt = 0; }
    } else {
      size_t step = 1 + (miss >> 5); if (step > 16) step = 16; if (step > n - i) step = n - i; miss++;
      for (size_t k = 0; k < step; k++) {
        tok[nt++] = in[i + k];
        if (nt == BLOCK) { write_block(&w, tok, nt, 0); nt = 0; }
      }
      i += step;
    }
  }
  write_block(&w, tok, nt, 1);
  if (w.cnt) { w.cnt = 8; flush(&w); }
  put_be32(out + w.pos, adler32(in, n));
  free(head); free(tok);
  return w.pos + 4;
}

static size_t chunk(uint8_t *out, size_t p, const char *tag, size_t len) { // datos ya en out+p+8
  put_be32(out + p, len); memcpy(out + p + 4, tag, 4);
  put_be32(out + p + 8 + len, crc32(out + p + 4, len + 4));
  return p + 12 + len;
}

void png_save(const char *path, const Image *im) { // filtro Up fijo en todas las filas
  size_t bpp = im->alpha ? 4 : 3, row = im->w * bpp, stride = row + 1, rn = stride * im->h;
  uint8_t *raw = xmalloc(rn), *a = calloc(row, 1), *b = xmalloc(row);
  for (size_t y = 0; y < im->h; y++) {
    const uint8_t *s = im->px + y * im->w * 4; uint8_t *d = raw + y * stride;
    if (im->alpha) memcpy(b, s, row);
    else for (size_t x = 0; x < im->w; x++) { b[x * 3] = s[x * 4]; b[x * 3 + 1] = s[x * 4 + 1]; b[x * 3 + 2] = s[x * 4 + 2]; }
    *d++ = 2;
    size_t i = 0;
    for (; i + 32 <= row; i += 32) _mm256_storeu_si256((void *)(d + i), _mm256_sub_epi8(_mm256_loadu_si256((void *)(b + i)), _mm256_loadu_si256((void *)(a + i))));
    for (; i < row; i++) d[i] = b[i] - a[i];
    uint8_t *t = a; a = b; b = t;
  }
  uint8_t *out = xmalloc(rn + rn / 8 + 4096);
  memcpy(out, "\x89PNG\r\n\x1a\n", 8);
  put_be32(out + 16, im->w); put_be32(out + 20, im->h);
  out[24] = 8; out[25] = im->alpha ? 6 : 2; out[26] = out[27] = out[28] = 0;
  size_t p = chunk(out, 8, "IHDR", 13);
  p = chunk(out, p, "IDAT", deflate_zlib(raw, rn, out + p + 8));
  p = chunk(out, p, "IEND", 0);
  FILE *f = fopen(path, "wb"); if (!f || fwrite(out, 1, p, f) != p) die(path); fclose(f);
  free(raw); free(a); free(b); free(out);
}

// ---------- Kernel: gaussiano separable en punto fijo, AVX2 ----------
// Vertical u8 -> i16 (Q6) a una única fila temporal con bordes replicados; horizontal i16 -> u8.
// Pesos Q14 de 31 taps plegados por simetría en 16 términos = 8 parejas para vpmaddwd.
static void weights(int16_t wt[16]) {
  double g[16], s = 0; int sum = 0;
  for (int i = 0; i <= RADIUS; i++) { g[i] = exp(-(i * i) / (2 * SIGMA * SIGMA)); s += i ? 2 * g[i] : g[i]; }
  for (int i = 1; i <= RADIUS; i++) { wt[i] = (int16_t)floor(g[i] / s * 16384 + 0.5); sum += 2 * wt[i]; }
  wt[0] = 16384 - sum;
}

uint8_t *blur(const uint8_t *src, uint32_t w, uint32_t h, uint8_t *reuse) {
  size_t row = (size_t)w * 4;
  if (row < 16) die("imagen demasiado estrecha");
  uint8_t *dst = reuse ? reuse : xmalloc(row * h);
  int16_t wt[16]; weights(wt);
  __m256i wv[8];
  for (int k = 0; k < 8; k++) wv[k] = _mm256_set1_epi32((uint16_t)wt[2 * k] | (int32_t)wt[2 * k + 1] << 16);
  const size_t pad = RADIUS * 4;
  int16_t *tmp = xmalloc((row + 2 * pad) * 2);
  const __m256i rv = _mm256_set1_epi32(1 << 7), rh = _mm256_set1_epi32(1 << 19);
  for (size_t y = 0; y < h; y++) {
    const uint8_t *up[16], *dn[16];
    for (size_t k = 0; k < 16; k++) {
      up[k] = src + (y >= k ? y - k : 0) * row;
      dn[k] = src + (y + k < h ? y + k : h - 1) * row;
    }
    for (size_t x = 0;;) {
      __m256i lo = rv, hi = rv;
      for (int k = 0; k < 8; k++) {
        #define LD(p) _mm256_cvtepu8_epi16(_mm_loadu_si128((const void *)((p) + x)))
        __m256i a = k ? _mm256_add_epi16(LD(up[2 * k]), LD(dn[2 * k])) : LD(up[0]);
        __m256i b = _mm256_add_epi16(LD(up[2 * k + 1]), LD(dn[2 * k + 1]));
        lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(a, b), wv[k]));
        hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(a, b), wv[k]));
      }
      _mm256_storeu_si256((void *)(tmp + pad + x), _mm256_packs_epi32(_mm256_srai_epi32(lo, 8), _mm256_srai_epi32(hi, 8)));
      if (x + 16 == row) break;
      x = x + 32 <= row ? x + 16 : row - 16;
    }
    for (size_t i = 0; i < pad; i++) { tmp[i] = tmp[pad + (i & 3)]; tmp[pad + row + i] = tmp[pad + row - 4 + (i & 3)]; }
    uint8_t *d = dst + y * row;
    for (size_t x = 0;;) {
      const int16_t *c = tmp + pad + x;
      __m256i lo = rh, hi = rh;
      for (int k = 0; k < 8; k++) {
        #define L16(o) _mm256_loadu_si256((const void *)(c + (o)))
        __m256i a = k ? _mm256_add_epi16(L16(-8 * k), L16(8 * k)) : L16(0);
        __m256i b = _mm256_add_epi16(L16(-8 * k - 4), L16(8 * k + 4));
        lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(a, b), wv[k]));
        hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(a, b), wv[k]));
      }
      __m256i r = _mm256_packs_epi32(_mm256_srai_epi32(lo, 20), _mm256_srai_epi32(hi, 20));
      _mm_storeu_si128((void *)(d + x), _mm_packus_epi16(_mm256_castsi256_si128(r), _mm256_extracti128_si256(r, 1)));
      if (x + 16 == row) break;
      x = x + 32 <= row ? x + 16 : row - 16;
    }
  }
  free(tmp);
  return dst;
}
