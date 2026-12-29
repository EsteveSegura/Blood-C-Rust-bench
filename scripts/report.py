#!/usr/bin/env python3
"""results/*.csv -> results/summary.md y results/summary.json"""
import csv, json, statistics as st
from collections import defaultdict
R = lambda f: list(csv.DictReader(open(f"results/{f}.csv")))
def p95(x): x = sorted(x); k = (len(x) - 1) * .95; i = int(k); return x[i] + (x[min(i + 1, len(x) - 1)] - x[i]) * (k - i)
stats = lambda x: {"mediana": st.median(x), "p95": p95(x), "desv": st.stdev(x), "cv_pct": 100 * st.stdev(x) / st.mean(x), "min": min(x), "n": len(x)}

kern = defaultdict(lambda: defaultdict(float)); proc = defaultdict(list); rss = defaultdict(list); cpu = defaultdict(list); steal = []
for r in R("kernel"): kern[r["variante"]][r["vuelta"]] += int(r["ns"]) / 1e6            # suma de las 4 imágenes
for r in R("process"):
    proc[r["variante"]].append(int(r["wall_ns"]) / 1e6); rss[r["variante"]].append(int(r["maxrss_kb"]) / 1024)
    cpu[r["variante"]].append((float(r["user_s"]) + float(r["sys_s"])) * 1000); steal.append(float(r["steal_pct"]))
stage = defaultdict(lambda: defaultdict(lambda: [0, 0, 0])); size = defaultdict(dict)
for r in R("stages"):
    for i, k in enumerate(("decode_ns", "blur_ns", "encode_ns")): stage[r["variante"]][r["vuelta"]][i] += int(r[k]) / 1e6
    size[r["variante"]][r["imagen"]] = int(r["bytes_png"])
K = {v: stats(list(d.values())) for v, d in kern.items()}; P = {v: stats(x) for v, x in proc.items()}
S = {v: [st.median(x[i] for x in d.values()) for i in range(3)] for v, d in stage.items()}
B = {r["variante"]: r for r in R("build")}
json.dump({"kernel_ms": K, "proceso_ms": P, "etapas_ms": S, "rss_mb": {v: st.median(x) for v, x in rss.items()}, "bytes_png": {v: sum(d.values()) for v, d in size.items()}}, open("results/summary.json", "w"), indent=1, ensure_ascii=False)

N = {"c_simple": "C: libpng + bucle simple, `-O3`", "rust_simple": "Rust: crate `image`, `--release`", "blood_simple": "Blood: paquete `image` + bucle simple, `--release`",
     "c_simple_v3": "C: igual, `-O3 -march=x86-64-v3`", "rust_simple_v3": "Rust: igual, `target-cpu=x86-64-v3`",
     "blood_simple_generic": "Blood: igual, `BLOOD_CPU=generic`", "blood_rewrite_generic": "Blood reescrito, `BLOOD_CPU=generic`",
     "c_rewrite": "C reescrito, v3", "rust_rewrite": "Rust reescrito, v3", "blood_rewrite": "Blood reescrito (v3 por defecto)",
     "c_simple_v3_zlib1": "C ronda 2 con zlib nivel 1", "rust_naive": "Rust, bucle simple propio, genérico", "rust_naive_v3": "Rust, bucle simple propio, v3"}
o = []
def table(title, D, vs, base):
    o.append(f"\n**{title}** (ms, suma de las 4 imágenes; menos es mejor)\n\n| Variante | Mediana | p95 | Desv. | CV | vs {N[base].split(':')[0].split(',')[0]} |\n|---|--:|--:|--:|--:|--:|")
    for v in vs:
        d = D[v]; o.append(f"| {N[v]} | {d['mediana']:.0f} | {d['p95']:.0f} | {d['desv']:.1f} | {d['cv_pct']:.1f}% | {d['mediana'] / D[base]['mediana']:.2f}× |")
rounds = [("Ronda 1: como lo haría cualquiera", ["c_simple", "rust_simple", "blood_simple"]), ("Ronda 2: mismos flags (x86-64-v3)", ["c_simple_v3", "rust_simple_v3", "blood_simple"]), ("Ronda 3: misma reescritura", ["c_rewrite", "rust_rewrite", "blood_rewrite"])]
for t, vs in rounds:
    o.append(f"\n### {t}"); table("Kernel", K, vs, vs[0]); table("Proceso completo", P, vs, vs[0])
o.append("\n### Controles"); table("Kernel", K, ["c_simple", "c_simple_v3", "rust_naive", "rust_naive_v3", "blood_simple_generic", "blood_simple", "blood_rewrite_generic", "blood_rewrite"], "c_simple")
table("Proceso completo", P, ["c_simple_v3", "c_simple_v3_zlib1", "blood_simple_generic", "blood_simple", "blood_rewrite_generic", "blood_rewrite"], "c_simple_v3")
o.append("\n### Desglose del proceso completo (mediana, ms) y tamaño de salida\n\n| Variante | Leer PNG | Blur | Escribir PNG | PNG generados |\n|---|--:|--:|--:|--:|")
for v in S: o.append(f"| {N[v]} | {S[v][0]:.0f} | {S[v][1]:.0f} | {S[v][2]:.0f} | {sum(size[v].values()) / 1e6:.1f} MB |")
o.append("\n### Binario, compilación y memoria\n\n| Variante | Binario (strip) | Compilación limpia | RSS máx. |\n|---|--:|--:|--:|")
for v, b in B.items(): o.append(f"| {N[v]} | {int(b['bytes_strip']) / 1024:.0f} KiB | {float(b['segundos_compilacion']):.1f} s | {st.median(rss[v]):.0f} MB |")
cvs = [d["cv_pct"] for D in (K, P) for d in D.values()]
o.append(f"\nRuido: {K['c_simple']['n']} vueltas; CV mediano {st.median(cvs):.1f}%, máximo {max(cvs):.1f}%; tiempo robado por el hipervisor (steal), mediana {st.median(steal):.2f}%, máximo {max(steal):.2f}%.")
open("results/summary.md", "w").write("# Resultados\n" + "\n".join(o) + "\n"); print("\n".join(o))
