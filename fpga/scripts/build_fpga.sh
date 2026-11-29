#!/usr/bin/env bash
# Genera el sistema de Platform Designer, compila el proyecto de Quartus, programa la FPGA
# por JTAG o genera el .rbf que U-Boot carga desde la microSD para que la placa arranque sola.
# Uso: fpga/scripts/build_fpga.sh [sistema|compilar|memoria|programar|rbf|todo]
#   memoria : actualiza ram.hex en el .sof sin recompilar (Nios V embebido)
#   rbf     : convierte el .sof a output_files/reproductor.rbf comprimido (MSEL = 01010, FPP x32)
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
    programar) programar ;;
    rbf)       rbf ;;
    todo)      sistema; "$ROOT/sw/niosv/build.sh" control hex; compilar; rbf; programar ;;
    *) echo "uso: $0 [sistema|compilar|memoria|programar|rbf|todo]" >&2; exit 2 ;;
esac
