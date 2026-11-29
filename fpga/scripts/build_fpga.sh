#!/usr/bin/env bash
# Genera el sistema de Platform Designer, compila el proyecto de Quartus, programa la FPGA
# por JTAG o genera el .rbf que U-Boot carga desde la microSD para que la placa arranque sola.
# Uso: fpga/scripts/build_fpga.sh [sistema|compilar|memoria|reportes|programar|rbf|todo]
#   memoria  : actualiza ram.hex en el .sof sin recompilar (Nios V embebido)
#   reportes : ejecuta PowerPlay Power Analyzer y resume recursos/potencia de Quartus
#   rbf      : convierte el .sof a output_files/reproductor.rbf comprimido (MSEL = 01010, FPP x32)
set -euo pipefail
QDIR="$(cd "$(dirname "$0")/../quartus" && pwd)"
ROOT="$(cd "$QDIR/../.." && pwd)"
SEARCH='../ip/**/*,$'
cd "$QDIR"
mkdir -p logs

sistema() {
    qsys-script --script=../scripts/build_system.tcl --search-path="$SEARCH" 2>&1 | tee logs/qsys-script.log
    qsys-generate reproductor_soc.qsys --synthesis=VERILOG --search-path="$SEARCH" \
        --output-directory=reproductor_soc 2>&1 | tee logs/qsys-generate.log
}

requiere_hex() {
    [[ -f ram.hex ]] || { echo "Falta fpga/quartus/ram.hex: ejecutar sw/niosv/build.sh control hex" >&2; exit 1; }
}

resumen() {
    grep -E "Critical Warning" logs/quartus.log | head -10 || true
    grep -E "Fitter Status|Logic utilization|Total registers|Total block memory bits|Total RAM Blocks|Total DSP Blocks" \
        output_files/reproductor.fit.summary || true
    grep -m1 -A0 "Worst-case Slack" output_files/reproductor.sta.rpt | tr -s ' ' || true
}

compilar() {
    requiere_hex
    quartus_sh --flow compile reproductor > logs/quartus.log 2>&1 || { grep -E "^Error" logs/quartus.log | head -20; exit 1; }
    resumen
}

memoria() {
    requiere_hex
    { quartus_cdb reproductor -c reproductor --update_mif && quartus_asm reproductor -c reproductor; } \
        > logs/memoria.log 2>&1 || { grep -E "^Error|Critical Warning" logs/memoria.log | head -20; exit 1; }
    grep -E "Critical Warning" logs/memoria.log | head -5 || true
    ls -l output_files/reproductor.sof
}

reportes() {
    [[ -f output_files/reproductor.fit.rpt ]] || {
        echo "Falta output_files/reproductor.fit.rpt: ejecutar primero fpga/scripts/build_fpga.sh compilar" >&2
        exit 1
    }
    quartus_pow --read_settings_files=on --write_settings_files=off reproductor -c reproductor \
        > logs/pow.log 2>&1 || { grep -E "^Error" logs/pow.log | head -20; exit 1; }

    {
        echo "=== Resumen global del Fitter (reproductor.fit.summary) ==="
        cat output_files/reproductor.fit.summary || true
        echo ""
        echo "=== Utilizacion por entidad (reproductor.fit.rpt) ==="
        awk '
            /; Fitter Resource Utilization by Entity/ { in_tbl = 1; next }
            in_tbl && /^\+--/ { sep++; next }
            in_tbl && sep >= 3 && /^$/ { exit }
            in_tbl && sep == 2 && ($0 ~ /\|reproductor_top[[:space:]]*;/ || $0 ~ /audio_proc_0[[:space:]]*;/ || $0 ~ /u_fifo[[:space:]]*;/ || $0 ~ /u_fir[[:space:]]*;/ || $0 ~ /:cpu[[:space:]]*;/ || $0 ~ /:ram[[:space:]]*;/ || $0 ~ /:mailbox[[:space:]]*;/ || $0 ~ /:audio[[:space:]]*;/ || $0 ~ /:adc[[:space:]]*;/ || $0 ~ /:hps_0[[:space:]]*;/ || $0 ~ /:mm_interconnect_0[[:space:]]*;/) {
                n = split($0, c, ";")
                for (i = 1; i <= n; i++) gsub(/^[[:space:]]+|[[:space:]]+$/, "", c[i])
                printf "%-55s ALMs=%-14s Comb=%-11s Regs=%-11s MemBits=%-10s M10K=%-5s DSP=%s\n", c[2], c[3], c[8], c[9], c[11], c[12], c[13]
            }
        ' output_files/reproductor.fit.rpt || true
        echo ""
        echo "=== Temporizacion (reproductor.sta.rpt) ==="
        awk '
            /; Slow 1100mV 85C Model Fmax Summary/ && !seen_hdr { in_fmax = 1; print; next }
            in_fmax && /^$/ && seen_row { seen_hdr = 1; in_fmax = 0; next }
            in_fmax { print; if ($0 ~ /MHz/) seen_row = 1 }
        ' output_files/reproductor.sta.rpt || true
        grep -E "Worst-case Slack" output_files/reproductor.sta.rpt | head -6 || true
        echo ""
        echo "=== Consumo estimado PowerPlay (reproductor.pow.summary) ==="
        cat output_files/reproductor.pow.summary || true
    } | tee logs/resumen_recursos_potencia.txt
}

programar() {
    quartus_pgm -m jtag -o "p;output_files/reproductor.sof@2"
}

rbf() {
    quartus_cpf -c -o bitstream_compression=on output_files/reproductor.sof output_files/reproductor.rbf \
        > logs/cpf.log 2>&1 || { grep -E "Error" logs/cpf.log | head -10; exit 1; }
    ls -l output_files/reproductor.rbf
}

case "${1:-todo}" in
    sistema)   sistema ;;
    compilar)  compilar ;;
    memoria)   memoria ;;
    reportes)  reportes ;;
    programar) programar ;;
    rbf)       rbf ;;
    todo)      sistema; "$ROOT/sw/niosv/build.sh" control hex; compilar; rbf; programar ;;
    *) echo "uso: $0 [sistema|compilar|memoria|reportes|programar|rbf|todo]" >&2; exit 2 ;;
esac
