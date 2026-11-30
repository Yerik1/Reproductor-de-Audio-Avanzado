#!/usr/bin/env python3
"""Resume los reportes de Quartus del sistema completo y de audio_proc en tablas Markdown.

Lee del directorio de salida de Quartus:
  reproductor.fit.summary  resumen de recursos del sistema completo
  reproductor.fit.rpt      recursos por entidad (Fitter Resource Utilization by Entity)
  reproductor.sta.summary  holguras del peor caso por reloj
  reproductor.pow.summary  potencia total estimada
  reproductor.pow.rpt      supuestos y potencia por jerarquia

Uso: python3 tools/reporte_fpga.py [fpga/quartus/output_files] > reporte.md
"""
import pathlib
import re
import sys

TOP = "reproductor_top"
SOC = "reproductor_soc:u_soc"
CUSTOM = "audio_proc:audio_proc_0"

FIT_COLS = [
    ("ALMs needed [=A-B+C]", "ALMs"),
    ("Combinational ALUTs", "ALUTs"),
    ("Dedicated Logic Registers", "Registros"),
    ("Block Memory Bits", "Bits de memoria"),
    ("M10Ks", "M10K"),
    ("DSP Blocks", "DSP"),
]
POW_COLS = [
    ("Total Thermal Power by Hierarchy (1)", "Total"),
    ("Block Thermal Dynamic Power (1)", "Dinámica de bloques"),
    ("Routing Thermal Dynamic Power (1)", "Dinámica de ruteo"),
]


def summary(path):
    out = {}
    for line in path.read_text(errors="replace").splitlines():
        if " : " in line:
            k, v = line.split(" : ", 1)
            out[k.strip()] = v.strip()
    return out


def table(path, title):
    """Devuelve (encabezados, filas) de una tabla ';'-delimitada del reporte; cada fila es
    (profundidad, nodo, {columna: valor})."""
    lines = path.read_text(errors="replace").splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("; " + title))
    i = start + 1
    while not lines[i].startswith("+"):
        i += 1
    head = [c.strip() for c in lines[i + 1].strip().strip(";").split(";")]
    rows = []
    i += 3
    while i < len(lines) and lines[i].startswith(";"):
        raw = lines[i].strip()[1:].rstrip(";").split(";")
        cells = [c.strip() for c in raw]
        node = raw[0]
        depth = (len(node) - len(node.lstrip(" ")) - 1) // 3
        rows.append((depth, cells[0].strip("|"), dict(zip(head, cells))))
        i += 1
    return head, rows


def total(v):
    """'512.3 (242.0)' -> '512.3'; '289.33 mW (41.70 mW)' -> '289.33 mW'."""
    return re.sub(r"\s*\(.*\)$", "", v).strip()


def children(rows, parent):
    """Filas hijas directas de 'parent' (por nombre de nodo)."""
    for idx, (d, n, _) in enumerate(rows):
        if n == parent:
            out = []
            for d2, n2, c2 in rows[idx + 1:]:
                if d2 <= d:
                    break
                if d2 == d + 1:
                    out.append((n2, c2))
            return out
    return []


def node(rows, name):
    return next(c for _, n, c in rows if n == name)


def num(x):
    return f"{int(x):,}".replace(",", " ") if float(x).is_integer() else f"{x:.1f}"


def md(head, body):
    print("| " + " | ".join(head) + " |")
    print("|" + "---|" * len(head))
    for r in body:
        print("| " + " | ".join(r) + " |")
    print()


def label(n):
    entity, _, inst = n.partition(":")
    return f"`{inst or entity}` ({entity})" if inst else f"`{entity}`"


def main():
    d = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "fpga/quartus/output_files")
    fs = summary(d / "reproductor.fit.summary")
    print(f"Compilación: Quartus Prime {fs['Quartus Prime Version']}, dispositivo {fs['Device']}, "
          f"fitter: {fs['Fitter Status']}.\n")

    print("### Sistema completo\n")
    keys = ["Logic utilization (in ALMs)", "Total registers", "Total pins", "Total block memory bits",
            "Total RAM Blocks", "Total DSP Blocks", "Total PLLs", "Total DLLs"]
    md(["Recurso", "Uso"], [[k, fs[k]] for k in keys])

    _, fit = table(d / "reproductor.fit.rpt", "Fitter Resource Utilization by Entity")
    cols = [c for c, _ in FIT_COLS]
    top = node(fit, TOP)
    body = [["**Sistema completo** (`reproductor_top`)"] + [total(top[c]) for c in cols]]
    for n, c in children(fit, SOC):
        name = label(n)
        if n == CUSTOM:
            name = f"**{name}**"
        body.append([name] + [total(c[k]) for k in cols])
    print("### Por instancia del sistema\n")
    md(["Instancia"] + [h for _, h in FIT_COLS], body)

    cp = node(fit, CUSTOM)
    print("### Módulo propio `audio_proc`\n")
    body = [["**`audio_proc` completo**"] + [total(cp[c]) for c in cols]]
    for n, c in children(fit, CUSTOM):
        body.append([label(n)] + [total(c[k]) for k in cols])
    md(["Bloque"] + [h for _, h in FIT_COLS], body)

    print("### Comparación\n")
    body = []
    for c, h in FIT_COLS:
        a, b = float(total(top[c])), float(total(cp[c]))
        body.append([h, num(a), num(b), f"{100 * b / a:.1f} %" if a else "—"])
    md(["Recurso", "Sistema completo", "`audio_proc`", "Fracción"], body)

    print("### Tiempos (peor caso por tipo de análisis, en todas las esquinas)\n")
    sta = (d / "reproductor.sta.summary").read_text(errors="replace")
    worst = {}
    for t, s in re.findall(r"Type\s*:\s*(.+?)\nSlack\s*:\s*(\S+)", sta):
        m = re.match(r"(.+?) Model (.+?) '(.+)'", t)
        if not m:
            continue
        corner, kind, clk = m.groups()
        if kind not in worst or float(s) < float(worst[kind][0]):
            worst[kind] = (s, corner, clk.split("|")[-1])
    md(["Análisis", "Holgura mínima (ns)", "Esquina", "Reloj"],
       [[k, v[0], v[1], f"`{v[2]}`"] for k, v in worst.items()])

    ps = summary(d / "reproductor.pow.summary")
    print("### Potencia estimada\n")
    keys = ["Total Thermal Power Dissipation", "Core Dynamic Thermal Power Dissipation",
            "Core Static Thermal Power Dissipation", "I/O Thermal Power Dissipation",
            "Power Estimation Confidence"]
    md(["Concepto", "Valor"], [[k, ps[k]] for k in keys])

    _, st = table(d / "reproductor.pow.rpt", "Power Analyzer Settings")
    names = {n for _, n, _ in st}
    want = ["Default Power Toggle Rate", "Default Power Input I/O Toggle Rate", "Use vectorless estimation",
            "Use Input Files", "Device Power Characteristics", "Ambient Temperature",
            "Preset Cooling Solution", "Board thermal model", "Enable HPS"]
    md(["Supuesto", "Valor"], [[w, node(st, w)["Setting"]] for w in want if w in names])

    _, pw = table(d / "reproductor.pow.rpt", "Thermal Power Dissipation by Hierarchy")
    pcols = [c for c, _ in POW_COLS]
    top = node(pw, TOP)
    body = [["**Sistema completo** (`reproductor_top`)"] + [total(top[c]) for c in pcols]]
    for n, c in children(pw, SOC):
        name = label(n)
        if n == CUSTOM:
            name = f"**{name}**"
        body.append([name] + [total(c[k]) for k in pcols])
    print("### Potencia dinámica por instancia\n")
    md(["Instancia"] + [h for _, h in POW_COLS], body)


if __name__ == "__main__":
    main()
