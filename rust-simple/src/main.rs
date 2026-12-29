//! Rust "the way anyone would write it": `image` crate for everything (PNG and blur), untouched release profile.
use image::DynamicImage;
use std::{env, path::Path, time::Instant};

/// Control (BLUR=naive): the same textbook loop as c/simple.c and blood-simple, in safe Rust.
fn naive(src: &[u8], w: usize, h: usize) -> Vec<u8> {
    const R: isize = 15;
    let mut k = [0f32; 31];
    for i in -R..=R { k[(i + R) as usize] = (-((i * i) as f32) / (2.0 * 5.0 * 5.0)).exp() }
    let sum: f32 = k.iter().sum();
    for v in &mut k { *v /= sum }
    let mut tmp = vec![0f32; w * h * 4];
    let mut dst = vec![0u8; w * h * 4];
    for y in 0..h {
        for x in 0..w {
            let mut acc = [0f32; 4];
            for i in -R..=R {
                let p = (y * w + (x as isize + i).clamp(0, w as isize - 1) as usize) * 4;
                for c in 0..4 { acc[c] += k[(i + R) as usize] * src[p + c] as f32 }
            }
            for c in 0..4 { tmp[(y * w + x) * 4 + c] = acc[c] }
        }
    }
    for y in 0..h {
        for x in 0..w {
            let mut acc = [0f32; 4];
            for i in -R..=R {
                let p = ((y as isize + i).clamp(0, h as isize - 1) as usize * w + x) * 4;
                for c in 0..4 { acc[c] += k[(i + R) as usize] * tmp[p + c] }
            }
            for c in 0..4 { dst[(y * w + x) * 4 + c] = (acc[c] + 0.5) as u8 }
        }
    }
    dst
}

fn blur(img: &DynamicImage) -> DynamicImage {
    if env::var_os("BLUR").is_some_and(|v| v == "naive") {
        let (w, h) = (img.width(), img.height());
        let out = naive(img.as_bytes(), w as usize, h as usize);
        return DynamicImage::ImageRgba8(image::RgbaImage::from_raw(w, h, out).unwrap());
    }
    img.blur(5.0)
}

fn main() {
    let args: Vec<String> = env::args().collect();
    if args.len() < 4 { panic!("usage: full OUTDIR png... | kernel N png...") }
    for path in &args[3..] {
        let base = Path::new(path).file_name().unwrap().to_str().unwrap();
        let t0 = Instant::now();
        let img = image::open(path).unwrap();
        let alpha = img.color().has_alpha();
        let img = DynamicImage::ImageRgba8(img.into_rgba8()); // RGBA8 in memory, like C and Blood
        let t1 = Instant::now();
        if args[1] == "full" {
            let out = blur(&img);
            let t2 = Instant::now();
            let out = if alpha { out } else { DynamicImage::ImageRgb8(out.into_rgb8()) };
            out.save(Path::new(&args[2]).join(base)).unwrap();
            let t3 = Instant::now();
            println!("full,{base},{},{},{}", (t1 - t0).as_nanos(), (t2 - t1).as_nanos(), (t3 - t2).as_nanos());
        } else {
            for r in -1..args[2].parse::<i32>().unwrap() { // r = -1: warm-up
                let a = Instant::now();
                let out = blur(&img);
                let ns = a.elapsed().as_nanos();
                if r >= 0 { println!("kernel,{base},{r},{ns}") }
                drop(out);
            }
        }
    }
}
