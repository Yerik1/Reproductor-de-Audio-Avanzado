#!/usr/bin/env python3
"""Dibuja los diagramas de tiempo de audio_proc a partir de la simulacion del testbench.

Genera en el directorio de salida:
  tiempo_registros.png  esclavo Avalon-MM: lecturas (latencia 1), escritura de CTRL con FLUSH
  tiempo_muestra.png    una muestra estereo: FIFO -> motor FIR (pasa-bajos) -> Audio Core
  tiempo_audio_core.png maestro Avalon-MM: FIFOSPACE, izquierda y derecha con waitrequest

Uso:
  bash fpga/sim/audio_proc/run_iverilog.sh --vcd
  python3 tools/diagramas_tiempo.py fpga/sim/audio_proc/tb_audio_proc.vcd docs/img
"""
import pathlib
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

TB = "tb_audio_proc"
CLK_PS = 20000          # reloj de 50 MHz del testbench
FIRST_EDGE_PS = 10000   # primer flanco de subida

SIGNALS = {
    "address": f"{TB}.address", "read": f"{TB}.read", "readdata": f"{TB}.readdata",
    "write": f"{TB}.write", "writedata": f"{TB}.writedata",
    "m_address": f"{TB}.m_address", "m_read": f"{TB}.m_read", "m_write": f"{TB}.m_write",
    "m_writedata": f"{TB}.m_writedata", "m_readdata": f"{TB}.m_readdata",
    "m_waitrequest": f"{TB}.m_waitrequest",
    "flush": f"{TB}.dut.flush", "fifo_count": f"{TB}.dut.fifo_count", "pop": f"{TB}.dut.pop",
    "eng": f"{TB}.dut.eng", "out_valid": f"{TB}.dut.out_valid", "w_busy": f"{TB}.dut.w_busy",
    "wst": f"{TB}.dut.wst", "credits": f"{TB}.dut.credits", "sample_done": f"{TB}.dut.sample_done",
    "fir_state": f"{TB}.dut.u_fir.state", "fir_done": f"{TB}.dut.u_fir.done",
}

REGS = ["ID", "CTRL", "STATUS", "FIFO_SPACE", "DATA", "VOLUME", "PLAYED", "TIME", "TRACK",
        "UNDERRUN", "COEF_ADDR", "COEF_DATA", "OVERFLOW", "FIFO_DEPTH"]
NAMES = {
    "address": lambda v: REGS[v] if v < len(REGS) else hex(v),
    "m_address": lambda v: {4: "FIFOSPACE", 8: "LEFT", 12: "RIGHT"}.get(v, hex(v)),
    "eng": lambda v: ["IDLE", "LOAD", "WAIT"][v] if v < 3 else str(v),
    "wst": lambda v: ["IDLE", "RD", "WL", "WR", "BACKOFF"][v] if v < 5 else str(v),
    "fir_state": lambda v: ["CLEAR", "IDLE", "MAC", "DRAIN", "SCALE", "VOL", "OUT"][v] if v < 7 else str(v),
}


def parse(path):
    """Cambios (tiempo_ps, valor) de las senales de SIGNALS."""
    ids, scope = {}, []
    wanted = {v: k for k, v in SIGNALS.items()}
    changes = {k: [] for k in SIGNALS}
    t = 0
    with open(path, "r", errors="replace") as f:
        for line in f:
            if line.startswith("$scope"):
                scope.append(line.split()[2])
            elif line.startswith("$upscope"):
                scope.pop()
            elif line.startswith("$var"):
                p = line.split()
                full = ".".join(scope + [p[4]])
                if full in wanted:
                    ids.setdefault(p[3], []).append(wanted[full])
            elif line.startswith("$enddefinitions"):
                break
        for line in f:
            c = line[0]
            if c == "#":
                t = int(line[1:])
            elif c in "01xzXZ":
                k = line[1:].strip()
                if k in ids:
                    v = int(c) if c in "01" else None
                    for n in ids[k]:
                        changes[n].append((t, v))
            elif c == "b":
                val, k = line[1:].split()
                if k in ids:
                    v = int(val, 2) if set(val) <= {"0", "1"} else None
                    for n in ids[k]:
                        changes[n].append((t, v))
    return changes


def value_at(ch, t):
    v = None
    for tt, vv in ch:
        if tt > t:
            break
        v = vv
    return v


def first(ch, pred, after=0):
    for t, v in ch:
        if t >= after and v is not None and pred(v):
            return t
    raise ValueError("evento no encontrado")


def edge(t):
    """Flanco de subida del reloj en o antes de t."""
    return FIRST_EDGE_PS + ((t - FIRST_EDGE_PS) // CLK_PS) * CLK_PS


HEXSIG = ("readdata", "writedata", "m_readdata", "m_writedata")
BITS = ("read", "write", "m_read", "m_write", "m_waitrequest", "flush", "pop", "out_valid", "w_busy",
        "sample_done", "fir_done")


def fmt(name, v):
    if name in NAMES:
        return NAMES[name](v)
    return f"0x{v:X}" if name in HEXSIG else str(v)


def panel(ax, changes, rows, t0, t1, ref, ppc, names=True, labels=None):
    """Dibuja las senales entre t0 y t1; el eje x cuenta ciclos desde ref; ppc: pixeles por ciclo."""
    cyc = lambda t: (t - ref) / CLK_PS
    span = (t1 - t0) / CLK_PS
    for i, name in enumerate(rows):
        y = len(rows) - 1 - i
        if name == "clk":
            xs, ys = [], []
            t = t0 - (t0 - FIRST_EDGE_PS) % CLK_PS
            while t <= t1:
                for dt, lv in ((0, 1), (CLK_PS // 2, 0)):
                    xs.append(cyc(t + dt)); ys.append(y + 0.15 + 0.6 * lv)
                t += CLK_PS
            ax.step(xs, ys, where="post", color="0.25", lw=1)
        else:
            ch = changes[name]
            pts = [(t0, value_at(ch, t0))] + [(t, v) for t, v in ch if t0 < t <= t1]
            pts.append((t1, pts[-1][1]))
            if name in BITS:
                ax.step([cyc(t) for t, _ in pts], [y + 0.15 + 0.6 * (v or 0) for _, v in pts],
                        where="post", color="C0", lw=1.6)
            else:
                for (ta, va), (tb, _) in zip(pts, pts[1:]):
                    if tb <= ta:
                        continue
                    xa, xb = cyc(ta), cyc(tb)
                    d = min(0.15 * span / 16, (xb - xa) / 2)
                    ax.fill([xa, xa + d, xb - d, xb, xb - d, xa + d],
                            [y + .45, y + .75, y + .75, y + .45, y + .15, y + .15],
                            facecolor="#e8f0fb", edgecolor="C0", lw=1)
                    if va is not None:
                        txt = fmt(name, va)
                        if (xb - xa) * ppc >= 7.2 * len(txt) + 6:
                            ax.text((xa + xb) / 2, y + .45, txt, ha="center", va="center", fontsize=7.5)
        if names:
            ax.text(cyc(t0) - span * 0.02, y + 0.45, (labels or {}).get(name, name), ha="right",
                    va="center", fontsize=9, family="monospace")
    ax.set_xlim(cyc(t0), cyc(t1))
    ax.set_ylim(-0.2, len(rows))
    ax.set_yticks([])
    for sp in ("left", "right", "top"):
        ax.spines[sp].set_visible(False)
    ax.grid(axis="x", color="0.9", lw=0.6)


def figure(changes, rows, windows, title, out, labels=None):
    """windows: lista de (t0, t1); varias ventanas se dibujan con el eje cortado."""
    ratios = [(t1 - t0) for t0, t1 in windows]
    fig, axes = plt.subplots(1, len(windows), figsize=(13, 0.48 * len(rows) + 1.2),
                             gridspec_kw={"width_ratios": ratios, "wspace": 0.04}, squeeze=False)
    ref = windows[0][0]
    width_px = 13 * 130 * (0.99 - 0.13)
    for j, (ax, (t0, t1)) in enumerate(zip(axes[0], windows)):
        ppc = width_px * ratios[j] / sum(ratios) / ((t1 - t0) / CLK_PS)
        panel(ax, changes, rows, t0, t1, ref, ppc, names=(j == 0), labels=labels)
        if j > 0:
            ax.spines["left"].set_visible(True)
            ax.spines["left"].set_linestyle((0, (3, 3)))
    fig.supxlabel("ciclos de reloj de 50 MHz (20 ns)", fontsize=10)
    fig.suptitle(title, fontsize=11)
    fig.subplots_adjust(left=0.13, right=0.99, top=0.9, bottom=0.12)
    fig.savefig(out, dpi=130)
    plt.close(fig)


def main():
    vcd, outdir = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    outdir.mkdir(parents=True, exist_ok=True)
    ch = parse(vcd)
    bus = {"address": "avs_address", "read": "avs_read", "readdata": "avs_readdata", "write": "avs_write",
           "writedata": "avs_writedata", "m_address": "avm_address", "m_read": "avm_read",
           "m_readdata": "avm_readdata", "m_write": "avm_write", "m_writedata": "avm_writedata",
           "m_waitrequest": "avm_waitrequest", "fir_state": "u_fir.state", "fir_done": "u_fir.done"}

    # 1. Esclavo: con la FIFO llena se leen FIFO_SPACE, STATUS y OVERFLOW, se escribe FLUSH y se relee FIFO_SPACE
    t_full = first(ch["fifo_count"], lambda v: v == 64)
    t_flush = first(ch["flush"], lambda v: v == 1, t_full)
    t0 = edge(t_flush) - 10 * CLK_PS
    figure(ch, ["clk", "address", "read", "readdata", "write", "writedata", "flush", "fifo_count"],
           [(t0, t0 + 17 * CLK_PS)],
           "Esclavo Avalon-MM: lecturas con latencia 1 y escritura de CTRL con FLUSH (FIFO de prueba de 64)",
           outdir / "tiempo_registros.png", labels=bus)

    # 2. Primera muestra del primer caso filtrado: inicio y final del calculo (eje cortado)
    t_mac = first(ch["fir_state"], lambda v: v == 2)
    t_pop = max(t for t, v in ch["pop"] if v == 1 and t <= t_mac)
    t_done = first(ch["sample_done"], lambda v: v == 1, t_mac)
    figure(ch, ["clk", "pop", "eng", "fir_state", "fir_done", "out_valid", "w_busy", "wst", "m_address",
                "m_write", "sample_done"],
           [(edge(t_pop) - 2 * CLK_PS, edge(t_pop) + 9 * CLK_PS), (edge(t_done) - 13 * CLK_PS, edge(t_done) + 3 * CLK_PS)],
           "Una muestra estéreo con el pasa-bajos: FIFO → motor FIR (127 taps) → volumen → Audio Core",
           outdir / "tiempo_muestra.png", labels=bus)

    # 3. Escritor al Audio Core: primer par con lectura de FIFOSPACE y waitrequest durante la escritura
    rd_rises = [t for t, v in ch["m_read"] if v == 1 and t > t_mac]
    for t_rd in rd_rises:
        t_sd = first(ch["sample_done"], lambda v: v == 1, t_rd)
        stall = any(v == 1 and t_rd < t < t_sd and value_at(ch["m_write"], t) == 1 for t, v in ch["m_waitrequest"])
        if stall:
            break
    t_ov = max(t for t, v in ch["out_valid"] if v == 1 and t <= t_rd)
    t0 = edge(t_ov) - 1 * CLK_PS
    figure(ch, ["clk", "out_valid", "w_busy", "wst", "credits", "m_address", "m_read", "m_readdata", "m_write",
                "m_writedata", "m_waitrequest", "sample_done"],
           [(t0, edge(t_sd) + 3 * CLK_PS)],
           "Maestro Avalon-MM hacia el Audio Core: lectura de FIFOSPACE y escritura de LEFTDATA y RIGHTDATA con waitrequest",
           outdir / "tiempo_audio_core.png", labels=bus)
    for p in ("tiempo_registros.png", "tiempo_muestra.png", "tiempo_audio_core.png"):
        print(outdir / p)


if __name__ == "__main__":
    main()
