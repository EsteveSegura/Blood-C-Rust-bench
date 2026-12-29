#!/usr/bin/env python3
"""Pasa las 50 imágenes por cada variante y compara píxeles. No cronometra (usa 3 núcleos)."""
import subprocess, os, sys, json, glob, hashlib
from multiprocessing import Pool
import numpy as np
from PIL import Image
IM = sorted(glob.glob("images/*.png")); OUT = "/dev/shm/verify"
V = {"c_simple": {}, "c_simple_v3": {}, "rust_simple": {}, "rust_simple_v3": {}, "rust_naive_v3": {"BLUR": "naive"}, "blood_simple": {}, "blood_simple_generic": {}, "c_rewrite": {}, "rust_rewrite": {}, "blood_rewrite": {}, "blood_rewrite_generic": {}}
REF = "c_simple"

def check(p):
    base = os.path.basename(p); res = {"imagen": base}; ims = {}; sha = {}; size = {}
    src = np.asarray(Image.open(p)); 
    for v, env in V.items():
        d = f"{OUT}/{base}.{v}"; os.makedirs(d, exist_ok=True); b = "rust_simple_v3" if v == "rust_naive_v3" else v
        subprocess.run([f"bin/{b}", "full", d, p], check=True, stdout=subprocess.DEVNULL, env={**os.environ, **env})
        f = f"{d}/{base}"; im = Image.open(f); ims[v] = np.asarray(im).astype(np.int16)
        assert im.mode == ("RGBA" if src.shape[2] == 4 else "RGB") and ims[v].shape == src.shape, (v, im.mode)
        data = open(f, "rb").read(); sha[v] = hashlib.sha256(data).hexdigest(); size[v] = len(data); os.remove(f); os.rmdir(d)
    r = ims[REF]
    for v, a in ims.items():
        d = np.abs(a - r); res[v] = {"max": int(d.max()), "media": float(d.mean()), "pct_distintos": float((d > 0).mean() * 100), "bytes_png": size[v]}
    res["rewrite_png_identicos"] = sha["c_rewrite"] == sha["rust_rewrite"] == sha["blood_rewrite"] == sha["blood_rewrite_generic"]
    return res

if __name__ == "__main__":
    with Pool(3) as p: R = p.map(check, IM, chunksize=1)
    os.makedirs("results", exist_ok=True); json.dump(R, open("results/verify.json", "w"), indent=1)
    ok = all(r["rewrite_png_identicos"] for r in R); worst = 0
    print(f"{len(R)} imágenes; referencia: {REF}")
    for v in V:
        m = max(r[v]["max"] for r in R); worst = max(worst, m)
        print(f"{v:24} dif. máx {m}  media {np.mean([r[v]['media'] for r in R]):.4f}  distintos {np.mean([r[v]['pct_distintos'] for r in R]):.2f}%  PNG total {sum(r[v]['bytes_png'] for r in R)/1e6:.1f} MB")
    print("PNG de las cuatro reescrituras idénticos byte a byte:", ok)
    sys.exit(0 if ok and worst <= 2 else 1)
