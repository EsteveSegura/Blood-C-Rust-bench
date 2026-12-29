#!/usr/bin/env python3
"""Cronometra: ROUNDS vueltas; en cada una se ejecutan todas las variantes en orden rotado, fijadas a un núcleo."""
import os, sys, csv, time, glob, random
ROUNDS = int(os.environ.get("ROUNDS", 12)); CORE = int(os.environ.get("CORE", 2)); OUT = "/dev/shm/bench-out"
IMGS = [glob.glob(f"images/{i}_*.png")[0] for i in ("00", "01", "39", "46")]
# nombre: (binario, entorno, ¿full?)
V = {
  "c_simple": ("c_simple", {}, 1), "c_simple_v3": ("c_simple_v3", {}, 1), "rust_simple": ("rust_simple", {}, 1), "rust_simple_v3": ("rust_simple_v3", {}, 1),
  "blood_simple": ("blood_simple", {}, 1), "blood_simple_generic": ("blood_simple_generic", {}, 1),
  "c_rewrite": ("c_rewrite", {}, 1), "rust_rewrite": ("rust_rewrite", {}, 1), "blood_rewrite": ("blood_rewrite", {}, 1), "blood_rewrite_generic": ("blood_rewrite_generic", {}, 1),
  "c_simple_v3_zlib1": ("c_simple_v3", {"PNG_LEVEL": "1"}, 1), "rust_naive": ("rust_simple", {"BLUR": "naive"}, 0), "rust_naive_v3": ("rust_simple_v3", {"BLUR": "naive"}, 0),
}

def run(binary, env, args):
    r, w = os.pipe(); t0 = time.perf_counter_ns(); pid = os.fork()
    if pid == 0:
        os.sched_setaffinity(0, {CORE}); os.dup2(w, 1); os.close(r); os.close(w)
        os.execve(f"bin/{binary}", [binary, *args], {**os.environ, **env})
    os.close(w); data = b""
    while c := os.read(r, 65536): data += c
    os.close(r); _, st, ru = os.wait4(pid, 0); wall = time.perf_counter_ns() - t0
    if st: sys.exit(f"{binary} falló: {st}")
    return wall, ru, [l.split(",") for l in data.decode().splitlines()]

def steal():
    f = open("/proc/stat").readline().split(); return int(f[8]), sum(map(int, f[1:9]))

if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True); os.makedirs("results", exist_ok=True); os.sched_setaffinity(0, {(CORE + 1) % os.cpu_count()})
    for p in IMGS: open(p, "rb").read()
    names = list(V); random.seed(1)
    fp = csv.writer(open("results/process.csv", "w")); fp.writerow("vuelta variante wall_ns user_s sys_s maxrss_kb steal_pct".split())
    fs = csv.writer(open("results/stages.csv", "w")); fs.writerow("vuelta variante imagen decode_ns blur_ns encode_ns bytes_png".split())
    fk = csv.writer(open("results/kernel.csv", "w")); fk.writerow("vuelta variante imagen ns".split())
    for r in range(-1, ROUNDS): # vuelta -1: calentamiento, se descarta
        order = names[:]; random.shuffle(order)
        for n in order:
            b, env, full = V[n]
            if full:
                s0 = steal(); wall, ru, rows = run(b, env, ["full", OUT, *IMGS]); s1 = steal()
                if r >= 0:
                    fp.writerow([r, n, wall, f"{ru.ru_utime:.4f}", f"{ru.ru_stime:.4f}", ru.ru_maxrss, f"{100*(s1[0]-s0[0])/max(1,s1[1]-s0[1]):.2f}"])
                    for x in rows: fs.writerow([r, n, *x[1:], os.path.getsize(f"{OUT}/{x[1]}")])
            if r >= 0: # kernel: el propio binario hace una pasada de calentamiento por imagen
                for x in run(b, env, ["kernel", "1", *IMGS])[2]: fk.writerow([r, n, x[1], x[3]])
        print(f"vuelta {r} hecha", flush=True)
