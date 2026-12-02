#!/usr/bin/env bash
# Plantilla del entorno de herramientas (equivale al env.sh del Taller 9 del curso).
# Uso: export QUARTUS_HOME=/ruta/a/altera_lite/25.1std (si no es la ruta por defecto)
#      source tools/env.example.sh
# Se carga con "source"; no se ejecuta. Rutas por defecto del instalador de
# Quartus Prime Lite 25.1std en Linux: ajústelas si instaló en otra carpeta.

export QUARTUS_HOME="${QUARTUS_HOME:-$HOME/altera_lite/25.1std}"
export QUARTUS_ROOTDIR="$QUARTUS_HOME/quartus"

# Quartus (quartus_sh, quartus_pgm...), Platform Designer (qsys-script, qsys-generate),
# Nios V (niosv-bsp, niosv-app, juart-terminal), compilador RISC-V de RiscFree y Questa.
export PATH="$QUARTUS_ROOTDIR/bin:$QUARTUS_ROOTDIR/sopc_builder/bin:$QUARTUS_HOME/niosv/bin:$QUARTUS_HOME/riscfree/toolchain/riscv32-unknown-elf/bin:$QUARTUS_HOME/questa_fse/bin:$PATH"

# Licencia gratuita de Questa Altera Starter (Intel Self-Service Licensing Center).
export LM_LICENSE_FILE="${LM_LICENSE_FILE:-$HOME/licencias/questa_license.dat}"

for herramienta in quartus_sh qsys-script qsys-generate niosv-bsp niosv-app riscv32-unknown-elf-gcc vsim; do
    command -v "$herramienta" >/dev/null 2>&1 || echo "Aviso: no se encontró $herramienta en el PATH; revise QUARTUS_HOME" >&2
done
