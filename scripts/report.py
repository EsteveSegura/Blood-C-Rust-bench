#!/usr/bin/env python3
"""results/*.csv -> results/summary.md and results/summary.json"""
import csv, json, statistics as st
from collections import defaultdict
R = lambda f: list(csv.DictReader(open(f"results/{f}.csv")))
def p95(x): x = sorted(x); k = (len(x) - 1) * .95; i = int(k); return x[i] + (x[min(i + 1, len(x) - 1)] - x[i]) * (k - i)
stats = lambda x: {"median": st.median(x), "p95": p95(x), "stdev": st.stdev(x), "cv_pct": 100 * st.stdev(x) / st.mean(x), "min": min(x), "n": len(x)}

kern = defaultdict(lambda: defaultdict(float)); proc = defaultdict(list); rss = defaultdict(list); cpu = defaultdict(list); steal = []
for r in R("kernel"): kern[r["variant"]][r["round"]] += int(r["ns"]) / 1e6            # sum of the 4 images
for r in R("process"):
    proc[r["variant"]].append(int(r["wall_ns"]) / 1e6); rss[r["variant"]].append(int(r["maxrss_kb"]) / 1024)
    cpu[r["variant"]].append((float(r["user_s"]) + float(r["sys_s"])) * 1000); steal.append(float(r["steal_pct"]))
stage = defaultdict(lambda: defaultdict(lambda: [0, 0, 0])); size = defaultdict(dict)
for r in R("stages"):
    for i, k in enumerate(("decode_ns", "blur_ns", "encode_ns")): stage[r["variant"]][r["round"]][i] += int(r[k]) / 1e6
    size[r["variant"]][r["image"]] = int(r["png_bytes"])
K = {v: stats(list(d.values())) for v, d in kern.items()}; P = {v: stats(x) for v, x in proc.items()}
S = {v: [st.median(x[i] for x in d.values()) for i in range(3)] for v, d in stage.items()}
B = {r["variant"]: r for r in R("build")}
json.dump({"kernel_ms": K, "process_ms": P, "stages_ms": S, "rss_mb": {v: st.median(x) for v, x in rss.items()}, "png_bytes": {v: sum(d.values()) for v, d in size.items()}}, open("results/summary.json", "w"), indent=1, ensure_ascii=False)

N = {"c_simple": "C: libpng + simple loop, `-O3`", "rust_simple": "Rust: `image` crate, `--release`", "blood_simple": "Blood: `image` package + simple loop, `--release`",
     "c_simple_v3": "C: same, `-O3 -march=x86-64-v3`", "rust_simple_v3": "Rust: same, `target-cpu=x86-64-v3`",
     "blood_simple_generic": "Blood: same, `BLOOD_CPU=generic`", "blood_rewrite_generic": "Blood rewrite, `BLOOD_CPU=generic`",
     "c_rewrite": "C rewrite, v3", "rust_rewrite": "Rust rewrite, v3", "blood_rewrite": "Blood rewrite (v3 by default)",
     "c_simple_v3_zlib1": "C round 2 with zlib level 1", "rust_naive": "Rust, own simple loop, generic", "rust_naive_v3": "Rust, own simple loop, v3"}
o = []
def table(title, D, vs, base):
    o.append(f"\n**{title}** (ms, sum of the 4 images; lower is better)\n\n| Variant | Median | p95 | Std. dev. | CV | vs {N[base].split(':')[0].split(',')[0]} |\n|---|--:|--:|--:|--:|--:|")
    for v in vs:
        d = D[v]; o.append(f"| {N[v]} | {d['median']:.0f} | {d['p95']:.0f} | {d['stdev']:.1f} | {d['cv_pct']:.1f}% | {d['median'] / D[base]['median']:.2f}× |")
rounds = [("Round 1: the way anyone would write it", ["c_simple", "rust_simple", "blood_simple"]), ("Round 2: same flags (x86-64-v3)", ["c_simple_v3", "rust_simple_v3", "blood_simple"]), ("Round 3: same rewrite", ["c_rewrite", "rust_rewrite", "blood_rewrite"])]
for t, vs in rounds:
    o.append(f"\n### {t}"); table("Kernel", K, vs, vs[0]); table("Full process", P, vs, vs[0])
o.append("\n### Controls"); table("Kernel", K, ["c_simple", "c_simple_v3", "rust_naive", "rust_naive_v3", "blood_simple_generic", "blood_simple", "blood_rewrite_generic", "blood_rewrite"], "c_simple")
table("Full process", P, ["c_simple_v3", "c_simple_v3_zlib1", "blood_simple_generic", "blood_simple", "blood_rewrite_generic", "blood_rewrite"], "c_simple_v3")
o.append("\n### Full process breakdown (median, ms) and output size\n\n| Variant | Read PNG | Blur | Write PNG | Generated PNGs |\n|---|--:|--:|--:|--:|")
for v in S: o.append(f"| {N[v]} | {S[v][0]:.0f} | {S[v][1]:.0f} | {S[v][2]:.0f} | {sum(size[v].values()) / 1e6:.1f} MB |")
o.append("\n### Binary, build and memory\n\n| Variant | Binary (stripped) | Clean build | Max RSS |\n|---|--:|--:|--:|")
for v, b in B.items(): o.append(f"| {N[v]} | {int(b['stripped_bytes']) / 1024:.0f} KiB | {float(b['build_seconds']):.1f} s | {st.median(rss[v]):.0f} MB |")
cvs = [d["cv_pct"] for D in (K, P) for d in D.values()]
o.append(f"\nNoise: {K['c_simple']['n']} rounds; median CV {st.median(cvs):.1f}%, maximum {max(cvs):.1f}%; time stolen by the hypervisor (steal), median {st.median(steal):.2f}%, maximum {max(steal):.2f}%.")
open("results/summary.md", "w").write("# Results\n" + "\n".join(o) + "\n"); print("\n".join(o))
