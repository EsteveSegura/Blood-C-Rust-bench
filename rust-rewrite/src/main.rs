//! Rust "reescrito": sin crates. Mismo diseño, constantes y orden de operaciones que c/rewrite.c y
//! blood/rewrite.blood; los tres generan PNG idénticos byte a byte. Todo es Rust seguro (con sus
//! comprobaciones de límites) salvo las cargas/escrituras SIMD, cuyos punteros salen de slices ya acotados.
use std::arch::x86_64::*;
use std::{env, fs, path::Path, time::Instant};

const SIGMA: f64 = 5.0;
const RADIUS: usize = 15;

struct Image { w: usize, h: usize, alpha: bool, px: Vec<u8> }

fn be32(p: &[u8], i: usize) -> u32 { u32::from_be_bytes(p[i..i + 4].try_into().unwrap()) }
fn le32(p: &[u8], i: usize) -> u32 { u32::from_le_bytes(p[i..i + 4].try_into().unwrap()) }
fn le64(p: &[u8], i: usize) -> u64 { u64::from_le_bytes(p[i..i + 8].try_into().unwrap()) }

// ---------- CRC-32 (slicing-by-8) y Adler-32 ----------
static CRC: [[u32; 256]; 8] = {
    let mut t = [[0u32; 256]; 8];
    let mut i = 0;
    while i < 256 { let mut c = i as u32; let mut k = 0; while k < 8 { c = if c & 1 != 0 { 0xEDB88320 ^ (c >> 1) } else { c >> 1 }; k += 1 } t[0][i] = c; i += 1 }
    let mut s = 1;
    while s < 8 { i = 0; while i < 256 { let p = t[s - 1][i]; t[s][i] = p >> 8 ^ t[0][(p & 255) as usize]; i += 1 } s += 1 }
    t
};
fn crc32(p: &[u8]) -> u32 {
    let mut c = !0u32;
    let mut it = p.chunks_exact(8);
    for q in &mut it {
        let a = le32(q, 0) ^ c;
        let b = le32(q, 4);
        c = CRC[7][(a & 255) as usize] ^ CRC[6][(a >> 8 & 255) as usize] ^ CRC[5][(a >> 16 & 255) as usize] ^ CRC[4][(a >> 24) as usize]
            ^ CRC[3][(b & 255) as usize] ^ CRC[2][(b >> 8 & 255) as usize] ^ CRC[1][(b >> 16 & 255) as usize] ^ CRC[0][(b >> 24) as usize];
    }
    for &x in it.remainder() { c = CRC[0][((c ^ x as u32) & 255) as usize] ^ c >> 8 }
    !c
}
fn adler32(p: &[u8]) -> u32 {
    let (mut a, mut b) = (1u32, 0u32);
    for q in p.chunks(5552) {
        for &x in q { a += x as u32; b += a }
        a %= 65521; b %= 65521;
    }
    b << 16 | a
}

// ---------- Inflate ----------
const FAST: u32 = 11;
struct Dec { fast: [u16; 1 << FAST], count: [u16; 16], sym: [u16; 288] } // fast: sym<<4 | len, 0 = código largo
fn rev(mut v: u32, n: u32) -> u32 { let mut r = 0; for _ in 0..n { r = r << 1 | (v & 1); v >>= 1 } r }
impl Dec {
    fn new() -> Dec { Dec { fast: [0; 1 << FAST], count: [0; 16], sym: [0; 288] } }
    fn build(&mut self, len: &[u8]) {
        self.fast.fill(0); self.count.fill(0);
        for &l in len { self.count[l as usize] += 1 }
        self.count[0] = 0;
        let (mut next, mut off) = ([0u32; 16], [0u32; 16]);
        let (mut code, mut o) = (0u32, 0u32);
        for l in 1..16 { code = (code + self.count[l - 1] as u32) << 1; next[l] = code; off[l] = o; o += self.count[l] as u32 }
        for (i, &l) in len.iter().enumerate() {
            if l == 0 { continue }
            let l = l as usize;
            self.sym[off[l] as usize] = i as u16; off[l] += 1;
            let c = next[l]; next[l] += 1;
            if l as u32 <= FAST {
                let mut r = rev(c, l as u32) as usize;
                while r < 1 << FAST { self.fast[r] = (i << 4 | l) as u16; r += 1 << l }
            }
        }
    }
    #[inline(always)]
    fn sym(&self, b: &mut Bits) -> u32 {
        let e = self.fast[(b.buf & ((1 << FAST) - 1)) as usize] as u32;
        if e != 0 { b.buf >>= e & 15; b.cnt -= e & 15; return e >> 4 }
        self.slow(b)
    }
    #[cold]
    fn slow(&self, b: &mut Bits) -> u32 {
        let (mut code, mut first, mut idx) = (0u32, 0u32, 0u32);
        for l in 1..16 {
            code |= b.take(1);
            let c = self.count[l] as u32;
            if code < first + c { return self.sym[(idx + code - first) as usize] as u32 }
            idx += c; first = (first + c) << 1; code <<= 1;
        }
        panic!("inflate: código inválido")
    }
}
struct Bits<'a> { data: &'a [u8], pos: usize, end: usize, buf: u64, cnt: u32 } // `data` lleva 16 bytes de relleno
impl Bits<'_> {
    #[inline(always)]
    fn refill(&mut self) {
        if self.pos > self.end + 8 { panic!("inflate: fin inesperado") }
        self.buf |= le64(self.data, self.pos) << self.cnt; self.pos += ((63 - self.cnt) >> 3) as usize; self.cnt |= 56;
    }
    #[inline(always)]
    fn take(&mut self, n: u32) -> u32 { let v = self.buf & ((1u64 << n) - 1); self.buf >>= n; self.cnt -= n; v as u32 }
}
static LB: [u16; 29] = [3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258];
static LX: [u8; 29] = [0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0];
static DB: [u16; 30] = [1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577];
static DX: [u8; 30] = [0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13];
static ORD: [usize; 19] = [16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15];

fn inflate_zlib(data: &[u8], n: usize, out: &mut [u8]) {
    let (mut lit, mut dst) = (Dec::new(), Dec::new());
    let mut b = Bits { data, pos: 2, end: n, buf: 0, cnt: 0 };
    let mut o = 0usize;
    let mut last = false;
    while !last {
        b.refill();
        last = b.take(1) == 1;
        let ty = b.take(2);
        if ty == 0 {
            b.take(b.cnt & 7);
            let mut p = b.pos - (b.cnt >> 3) as usize; b.buf = 0; b.cnt = 0;
            let len = data[p] as usize | (data[p + 1] as usize) << 8; p += 4;
            assert!(p + len <= n, "inflate: bloque stored");
            out[o..o + len].copy_from_slice(&data[p..p + len]); o += len; b.pos = p + len;
            continue;
        }
        assert!(ty != 3, "inflate: tipo");
        let mut len = [0u8; 320];
        if ty == 1 {
            for i in 0..288 { len[i] = if i < 144 { 8 } else if i < 256 { 9 } else if i < 280 { 7 } else { 8 } }
            lit.build(&len[..288]);
            dst.build(&[5; 30]);
        } else {
            let (hl, hd, hc) = (b.take(5) as usize + 257, b.take(5) as usize + 1, b.take(4) as usize + 4);
            for &s in &ORD[..hc] { b.refill(); len[s] = b.take(3) as u8 }
            lit.build(&len[..19]);
            len[..19].fill(0);
            let mut i = 0;
            while i < hl + hd {
                b.refill();
                let s = lit.sym(&mut b);
                let (v, r) = match s {
                    0..16 => (s as u8, 1),
                    16 => (len[i - 1], 3 + b.take(2)),
                    17 => (0, 3 + b.take(3)),
                    _ => (0, 11 + b.take(7)),
                };
                assert!(i + r as usize <= hl + hd, "inflate: longitudes");
                len[i..i + r as usize].fill(v); i += r as usize;
            }
            dst.build(&len[hl..hl + hd]);
            lit.build(&len[..hl]);
        }
        loop {
            b.refill();
            let mut s = lit.sym(&mut b);
            while s < 256 && b.cnt >= 30 { out[o] = s as u8; o += 1; s = lit.sym(&mut b) }
            if s < 256 { out[o] = s as u8; o += 1; continue }
            if s == 256 { break }
            let s = s as usize - 257;
            b.refill();
            let l = LB[s] as usize + b.take(LX[s] as u32) as usize;
            let ds = dst.sym(&mut b) as usize;
            let d = DB[ds] as usize + b.take(DX[ds] as u32) as usize;
            assert!(d <= o && o + l <= out.len(), "inflate: rango");
            if d >= 8 && o + l + 8 <= out.len() {
                let mut i = 0;
                while i < l { let v = le64(out, o - d + i); out[o + i..o + i + 8].copy_from_slice(&v.to_le_bytes()); i += 8 }
                o += l;
            } else { for _ in 0..l { out[o] = out[o - d]; o += 1 } }
        }
    }
    let tail = b.pos - (b.cnt >> 3) as usize;
    assert!(o == out.len() && tail + 4 <= n && be32(data, tail) == adler32(out), "inflate: adler");
}

// ---------- Decodificador PNG (8 bits, RGB/RGBA, sin entrelazado) ----------
fn unfilter(f: u8, cur: &mut [u8], up: &[u8], bpp: usize) {
    let n = cur.len();
    let up = &up[..n];
    match f {
        0 => {}
        1 => for i in bpp..n { cur[i] = cur[i].wrapping_add(cur[i - bpp]) },
        2 => {
            let mut i = 0;
            while i + 32 <= n {
                unsafe { // i + 32 <= n en ambas slices
                    let v = _mm256_add_epi8(_mm256_loadu_si256(cur.as_ptr().add(i).cast()), _mm256_loadu_si256(up.as_ptr().add(i).cast()));
                    _mm256_storeu_si256(cur.as_mut_ptr().add(i).cast(), v);
                }
                i += 32;
            }
            while i < n { cur[i] = cur[i].wrapping_add(up[i]); i += 1 }
        }
        3 => {
            for i in 0..bpp { cur[i] = cur[i].wrapping_add(up[i] >> 1) }
            for i in bpp..n { cur[i] = cur[i].wrapping_add(((cur[i - bpp] as u32 + up[i] as u32) >> 1) as u8) }
        }
        4 => {
            for i in 0..bpp { cur[i] = cur[i].wrapping_add(up[i]) }
            for i in bpp..n {
                let (a, b, c) = (cur[i - bpp] as i32, up[i] as i32, up[i - bpp] as i32);
                let (pa, pb, pc) = ((b - c).abs(), (a - c).abs(), (a + b - 2 * c).abs());
                let p = if pa <= pb && pa <= pc { a } else if pb <= pc { b } else { c };
                cur[i] = cur[i].wrapping_add(p as u8);
            }
        }
        _ => panic!("png: filtro"),
    }
}

fn png_read(path: &str) -> Image {
    let file = fs::read(path).unwrap();
    let n = file.len();
    assert!(n >= 33 && file.starts_with(b"\x89PNG\r\n\x1a\n"), "png: firma");
    let (w, h, alpha) = (be32(&file, 16) as usize, be32(&file, 20) as usize, file[25] == 6);
    assert!(file[24] == 8 && (file[25] == 2 || file[25] == 6) && file[28] == 0, "png: formato no soportado");
    let mut idat = Vec::with_capacity(n + 16);
    let mut p = 8;
    while p + 12 <= n {
        let len = be32(&file, p) as usize;
        assert!(crc32(&file[p + 4..p + 8 + len]) == be32(&file, p + 8 + len), "png: crc");
        if &file[p + 4..p + 8] == b"IDAT" { idat.extend_from_slice(&file[p + 8..p + 8 + len]) }
        p += 12 + len;
    }
    let zn = idat.len();
    idat.resize(zn + 16, 0);
    let bpp = if alpha { 4 } else { 3 };
    let (row, stride) = (w * bpp, w * bpp + 1);
    let mut raw = vec![0u8; stride * h];
    inflate_zlib(&idat, zn, &mut raw);
    let mut px = vec![0u8; w * h * 4];
    let zero = vec![0u8; row];
    let mut up: &[u8] = &zero;
    for (line, d) in raw.chunks_exact_mut(stride).zip(px.chunks_exact_mut(w * 4)) {
        let (f, cur) = line.split_first_mut().unwrap();
        unfilter(*f, cur, up, bpp);
        if alpha { d.copy_from_slice(cur) }
        else { for (d, s) in d.chunks_exact_mut(4).zip(cur.chunks_exact(3)) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = 255 } }
        up = cur;
    }
    Image { w, h, alpha, px }
}

// ---------- Deflate: LZ77 voraz de una sonda + Huffman dinámico ----------
const BLOCK: usize = 65536;
fn huff(freq: &[u32], max: usize, len: &mut [u8], code: &mut [u16]) {
    let mut key = [0u32; 288];
    let mut count = [0u32; 33];
    let mut m = 0;
    len.fill(0);
    for (i, &f) in freq.iter().enumerate() { if f != 0 { key[m] = f << 9 | i as u32; m += 1 } }
    if m == 0 { len[0] = 1; count[1] = 1 }
    else if m == 1 { len[(key[0] & 511) as usize] = 1; count[1] = 1 }
    else {
        key[..m].sort_unstable();
        let (mut w, mut parent) = ([0u32; 576], [0u32; 576]);
        for i in 0..m { w[i] = key[i] >> 9 }
        let (mut leaf, mut node) = (0, m);
        for end in m..2 * m - 1 {
            let mut s = 0;
            for _ in 0..2 {
                let pick = if leaf < m && (node >= end || w[leaf] <= w[node]) { leaf += 1; leaf - 1 } else { node += 1; node - 1 };
                s += w[pick]; parent[pick] = end as u32;
            }
            w[end] = s;
        }
        w[2 * m - 2] = 0; // reutiliza w como profundidad
        for i in (0..2 * m - 2).rev() { w[i] = w[parent[i] as usize] + 1; if i < m { count[(w[i] as usize).min(max)] += 1 } }
        let mut total: u32 = (1..=max).map(|l| count[l] << (max - l)).sum();
        while total > 1 << max {
            count[max] -= 1;
            for l in (1..max).rev() { if count[l] != 0 { count[l] -= 1; count[l + 1] += 2; break } }
            total -= 1;
        }
        let mut i = 0;
        for l in (1..=max).rev() { for _ in 0..count[l] { len[(key[i] & 511) as usize] = l as u8; i += 1 } }
    }
    let mut next = [0u32; 17];
    let mut c = 0;
    count[0] = 0;
    for l in 1..=max { c = (c + count[l - 1]) << 1; next[l] = c }
    for i in 0..len.len() { let l = len[i] as usize; if l != 0 { code[i] = rev(next[l], l as u32) as u16; next[l] += 1 } }
}

struct Wr<'a> { out: &'a mut [u8], pos: usize, acc: u64, cnt: u32 }
impl Wr<'_> {
    #[inline(always)]
    fn put(&mut self, v: u64, n: u32) { self.acc |= v << self.cnt; self.cnt += n }
    #[inline(always)]
    fn flush(&mut self) {
        self.out[self.pos..self.pos + 8].copy_from_slice(&self.acc.to_le_bytes());
        self.pos += (self.cnt >> 3) as usize; self.acc >>= self.cnt & 56; self.cnt &= 7;
    }
}
fn len_code(l: u32) -> u32 { // l = longitud - 3
    if l < 8 { return 257 + l }
    if l == 255 { return 285 }
    let k = l.ilog2(); 253 + k * 4 + (l >> (k - 2) & 3)
}
fn len_extra(l: u32) -> u32 { if l < 8 || l == 255 { 0 } else { l.ilog2() - 2 } }
fn dist_code(d: u32) -> u32 { if d < 4 { return d } let k = d.ilog2(); 2 * k + (d >> (k - 1) & 1) } // d = distancia - 1
fn dist_extra(d: u32) -> u32 { if d < 4 { 0 } else { d.ilog2() - 1 } }

fn write_block(w: &mut Wr, tok: &[u32], last: bool) {
    let (mut lf, mut df, mut cf) = ([0u32; 286], [0u32; 30], [0u32; 19]);
    let (mut ll, mut dl, mut cl) = ([0u8; 286], [0u8; 30], [0u8; 19]);
    let (mut lc, mut dc, mut cc) = ([0u16; 286], [0u16; 30], [0u16; 19]);
    for &t in tok {
        if t < 256 { lf[t as usize] += 1 } else { lf[len_code(t >> 16 & 255) as usize] += 1; df[dist_code(t & 32767) as usize] += 1 }
    }
    lf[256] = 1;
    huff(&lf, 15, &mut ll, &mut lc); huff(&df, 15, &mut dl, &mut dc);
    let (mut hl, mut hd) = (286, 30);
    while hl > 257 && ll[hl - 1] == 0 { hl -= 1 }
    while hd > 1 && dl[hd - 1] == 0 { hd -= 1 }
    let mut all = [0u8; 316];
    all[..hl].copy_from_slice(&ll[..hl]); all[hl..hl + hd].copy_from_slice(&dl[..hd]);
    let mut rle: Vec<(u8, u8)> = Vec::with_capacity(316); // (símbolo, extra)
    let (mut i, tot) = (0, hl + hd);
    while i < tot {
        let v = all[i];
        let mut r = 1;
        while i + r < tot && all[i + r] == v { r += 1 }
        i += r;
        if v == 0 {
            while r >= 11 { let k = r.min(138); rle.push((18, (k - 11) as u8)); r -= k }
            if r >= 3 { rle.push((17, (r - 3) as u8)); r = 0 }
        } else {
            rle.push((v, 0)); r -= 1;
            while r >= 3 { let k = r.min(6); rle.push((16, (k - 3) as u8)); r -= k }
        }
        for _ in 0..r { rle.push((v, 0)) }
    }
    for &(s, _) in &rle { cf[s as usize] += 1 }
    huff(&cf, 7, &mut cl, &mut cc);
    let mut hc = 19;
    while hc > 4 && cl[ORD[hc - 1]] == 0 { hc -= 1 }
    w.put(last as u64 | 2 << 1, 3); w.put(hl as u64 - 257, 5); w.put(hd as u64 - 1, 5); w.put(hc as u64 - 4, 4); w.flush();
    for &o in &ORD[..hc] { w.put(cl[o] as u64, 3); w.flush() }
    for &(s, x) in &rle {
        w.put(cc[s as usize] as u64, cl[s as usize] as u32);
        w.put(x as u64, match s { 0..16 => 0, 16 => 2, 17 => 3, _ => 7 }); w.flush();
    }
    for &t in tok {
        if t < 256 { w.put(lc[t as usize] as u64, ll[t as usize] as u32) }
        else {
            let (l, d) = (t >> 16 & 255, t & 32767);
            let (c, x, e, y) = (len_code(l) as usize, len_extra(l), dist_code(d) as usize, dist_extra(d));
            w.put(lc[c] as u64, ll[c] as u32); w.put((l & ((1 << x) - 1)) as u64, x);
            w.put(dc[e] as u64, dl[e] as u32); w.put((d & ((1 << y) - 1)) as u64, y);
        }
        w.flush();
    }
    w.put(lc[256] as u64, ll[256] as u32); w.flush();
}

fn deflate_zlib(data: &[u8], out: &mut [u8]) -> usize {
    let n = data.len();
    let mut head = vec![0u32; 1 << 15];
    let mut tok: Vec<u32> = Vec::with_capacity(BLOCK);
    out[0] = 0x78; out[1] = 0x01;
    let mut w = Wr { out, pos: 2, acc: 0, cnt: 0 };
    let (mut i, mut miss) = (0usize, 0usize);
    while i < n {
        let (mut len, mut dist) = (0usize, 0usize);
        if i + 8 <= n {
            let v = le32(data, i);
            let h = (v.wrapping_mul(0x9E3779B1) >> 17) as usize;
            let cand = head[h] as usize;
            head[h] = i as u32 + 1;
            if cand != 0 && i - (cand - 1) <= 32768 && le32(data, cand - 1) == v {
                let c = cand - 1;
                let max = (n - i).min(258);
                len = 4; dist = i - c;
                'ext: {
                    while len + 8 <= max {
                        let x = le64(data, i + len) ^ le64(data, c + len);
                        if x != 0 { len += (x.trailing_zeros() >> 3) as usize; break 'ext }
                        len += 8;
                    }
                    while len < max && data[i + len] == data[c + len] { len += 1 }
                }
            }
        }
        if len != 0 {
            tok.push(1 << 31 | (len as u32 - 3) << 16 | (dist as u32 - 1)); i += len; miss = 0;
            if tok.len() == BLOCK { write_block(&mut w, &tok, false); tok.clear() }
        } else {
            let step = (1 + (miss >> 5)).min(16).min(n - i);
            miss += 1;
            for &x in &data[i..i + step] {
                tok.push(x as u32);
                if tok.len() == BLOCK { write_block(&mut w, &tok, false); tok.clear() }
            }
            i += step;
        }
    }
    write_block(&mut w, &tok, true);
    if w.cnt != 0 { w.cnt = 8; w.flush() }
    let pos = w.pos;
    out[pos..pos + 4].copy_from_slice(&adler32(data).to_be_bytes());
    pos + 4
}

fn chunk(out: &mut [u8], p: usize, tag: &[u8; 4], len: usize) -> usize { // datos ya en out[p+8..]
    out[p..p + 4].copy_from_slice(&(len as u32).to_be_bytes());
    out[p + 4..p + 8].copy_from_slice(tag);
    let crc = crc32(&out[p + 4..p + 8 + len]);
    out[p + 8 + len..p + 12 + len].copy_from_slice(&crc.to_be_bytes());
    p + 12 + len
}

fn png_save(path: &Path, im: &Image) { // filtro Up fijo en todas las filas
    let bpp = if im.alpha { 4 } else { 3 };
    let (row, stride) = (im.w * bpp, im.w * bpp + 1);
    let rn = stride * im.h;
    let (mut raw, mut a, mut b) = (vec![0u8; rn], vec![0u8; row], vec![0u8; row]);
    for (s, d) in im.px.chunks_exact(im.w * 4).zip(raw.chunks_exact_mut(stride)) {
        if im.alpha { b.copy_from_slice(s) }
        else { for (b, s) in b.chunks_exact_mut(3).zip(s.chunks_exact(4)) { b[0] = s[0]; b[1] = s[1]; b[2] = s[2] } }
        d[0] = 2;
        let d = &mut d[1..];
        let mut i = 0;
        while i + 32 <= row {
            unsafe { // i + 32 <= row, longitud de las tres slices
                let v = _mm256_sub_epi8(_mm256_loadu_si256(b.as_ptr().add(i).cast()), _mm256_loadu_si256(a.as_ptr().add(i).cast()));
                _mm256_storeu_si256(d.as_mut_ptr().add(i).cast(), v);
            }
            i += 32;
        }
        while i < row { d[i] = b[i].wrapping_sub(a[i]); i += 1 }
        std::mem::swap(&mut a, &mut b);
    }
    let mut out = vec![0u8; rn + rn / 8 + 4096];
    out[..8].copy_from_slice(b"\x89PNG\r\n\x1a\n");
    out[16..20].copy_from_slice(&(im.w as u32).to_be_bytes());
    out[20..24].copy_from_slice(&(im.h as u32).to_be_bytes());
    out[24] = 8; out[25] = if im.alpha { 6 } else { 2 };
    let p = chunk(&mut out, 8, b"IHDR", 13);
    let z = deflate_zlib(&raw, &mut out[p + 8..]);
    let p = chunk(&mut out, p, b"IDAT", z);
    let p = chunk(&mut out, p, b"IEND", 0);
    fs::write(path, &out[..p]).unwrap();
}

// ---------- Kernel: gaussiano separable en punto fijo, AVX2 ----------
fn weights() -> [i16; 16] {
    let g: [f64; 16] = std::array::from_fn(|i| (-((i * i) as f64) / (2.0 * SIGMA * SIGMA)).exp());
    let s = g[0] + 2.0 * g[1..].iter().sum::<f64>();
    let mut wt = [0i16; 16];
    for i in 1..=RADIUS { wt[i] = (g[i] / s * 16384.0 + 0.5).floor() as i16 }
    wt[0] = (16384 - 2 * wt[1..].iter().map(|&x| x as i32).sum::<i32>()) as i16;
    wt
}

fn blur(src: &[u8], w: usize, h: usize, dst: &mut Vec<u8>) {
    let row = w * 4;
    const PAD: usize = RADIUS * 4;
    assert!(row >= 16 && src.len() == row * h);
    dst.resize(row * h, 0);
    let mut tmp = vec![0i16; row + 2 * PAD];
    let wt = weights();
    // SAFETY: cada carga vertical lee 16 bytes en x <= row-16 de una fila válida; cada carga horizontal
    // lee 16 i16 en PAD+x±60, dentro de tmp (row + 2*PAD); cada escritura cae en la fila y de dst.
    unsafe {
        let wv: [__m256i; 8] = std::array::from_fn(|k| _mm256_set1_epi32(wt[2 * k] as u16 as i32 | (wt[2 * k + 1] as i32) << 16));
        let (rv, rh) = (_mm256_set1_epi32(1 << 7), _mm256_set1_epi32(1 << 19));
        for y in 0..h {
            let up: [*const u8; 16] = std::array::from_fn(|k| src[y.saturating_sub(k) * row..][..row].as_ptr());
            let dn: [*const u8; 16] = std::array::from_fn(|k| src[(y + k).min(h - 1) * row..][..row].as_ptr());
            let mut x = 0;
            loop {
                let ld = |p: *const u8| _mm256_cvtepu8_epi16(_mm_loadu_si128(p.add(x).cast()));
                let (mut lo, mut hi) = (rv, rv);
                for k in 0..8 {
                    let a = if k != 0 { _mm256_add_epi16(ld(up[2 * k]), ld(dn[2 * k])) } else { ld(up[0]) };
                    let b = _mm256_add_epi16(ld(up[2 * k + 1]), ld(dn[2 * k + 1]));
                    lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(a, b), wv[k]));
                    hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(a, b), wv[k]));
                }
                _mm256_storeu_si256(tmp.as_mut_ptr().add(PAD + x).cast(), _mm256_packs_epi32(_mm256_srai_epi32::<8>(lo), _mm256_srai_epi32::<8>(hi)));
                if x + 16 == row { break }
                x = if x + 32 <= row { x + 16 } else { row - 16 };
            }
            for i in 0..PAD { tmp[i] = tmp[PAD + (i & 3)]; tmp[PAD + row + i] = tmp[PAD + row - 4 + (i & 3)] }
            let d = dst[y * row..][..row].as_mut_ptr();
            let mut x = 0;
            loop {
                let c = tmp.as_ptr().add(PAD + x);
                let l16 = |o: isize| _mm256_loadu_si256(c.offset(o).cast());
                let (mut lo, mut hi) = (rh, rh);
                for k in 0..8isize {
                    let a = if k != 0 { _mm256_add_epi16(l16(-8 * k), l16(8 * k)) } else { l16(0) };
                    let b = _mm256_add_epi16(l16(-8 * k - 4), l16(8 * k + 4));
                    lo = _mm256_add_epi32(lo, _mm256_madd_epi16(_mm256_unpacklo_epi16(a, b), wv[k as usize]));
                    hi = _mm256_add_epi32(hi, _mm256_madd_epi16(_mm256_unpackhi_epi16(a, b), wv[k as usize]));
                }
                let r = _mm256_packs_epi32(_mm256_srai_epi32::<20>(lo), _mm256_srai_epi32::<20>(hi));
                _mm_storeu_si128(d.add(x).cast(), _mm_packus_epi16(_mm256_castsi256_si128(r), _mm256_extracti128_si256::<1>(r)));
                if x + 16 == row { break }
                x = if x + 32 <= row { x + 16 } else { row - 16 };
            }
        }
    }
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 4 { panic!("uso: full OUTDIR png... | kernel N png...") }
    for path in &args[3..] {
        let base = Path::new(path).file_name().unwrap().to_str().unwrap();
        let t0 = Instant::now();
        let im = png_read(path);
        let t1 = Instant::now();
        let mut out = Vec::new();
        if args[1] == "full" {
            blur(&im.px, im.w, im.h, &mut out);
            let t2 = Instant::now();
            png_save(&Path::new(&args[2]).join(base), &Image { px: out, ..im });
            let t3 = Instant::now();
            println!("full,{base},{},{},{}", (t1 - t0).as_nanos(), (t2 - t1).as_nanos(), (t3 - t2).as_nanos());
        } else {
            for r in -1..args[2].parse::<i32>().unwrap() { // r = -1: calentamiento
                let a = Instant::now();
                blur(&im.px, im.w, im.h, &mut out);
                let ns = a.elapsed().as_nanos();
                if r >= 0 { println!("kernel,{base},{r},{ns}") }
            }
        }
    }
}
