# Herramientas de ingeniería

**Issue:** DOC-06 · Versiones tomadas el 29 nov 2026 en la VM de desarrollo (`versiones.txt`) y de la consola de la placa.

## Herramientas y versiones

| Herramienta | Versión | Uso en el proyecto |
|---|---|---|
| Quartus Prime Lite | 25.1std.0 Build 1129 | Síntesis, fitter, análisis de tiempos (`quartus_sh`), Power Analyzer (`quartus_pow`), actualización de la RAM del Nios V sin recompilar (`quartus_cdb --update_mif`, `quartus_asm`), `.rbf` comprimido (`quartus_cpf`), programación por JTAG (`quartus_pgm`) |
| Platform Designer | La de Quartus 25.1 | El sistema se genera desde Tcl con `qsys-script` y `qsys-generate`, sin editar el `.qsys` a mano |
| Herramientas del Nios V | Las de Quartus 25.1 | `niosv-bsp` y `niosv-app` (BSP HAL y aplicación CMake), `niosv-download`, `juart-terminal` |
| `riscv32-unknown-elf-gcc` | 13.2.0 | Compilación del programa `control` del Nios V/m |
| CMake | 3.28.3 | Proyecto generado por `niosv-app` |
| Questa Altera Starter FPGA Edition | 2025.2 | Verificación aislada de `audio_proc` |
| Icarus Verilog | 12.0 | Verificación aislada de `audio_proc` y volcado de señales para los diagramas de tiempo |
| `arm-linux-gnueabihf-gcc` | 13.3.0 (Ubuntu 24.04) | Reproductor del HPS, enlazado estático |
| `gcc` | 13.3.0 | Pruebas del software en la PC (`make test`) |
| Python | 3.12.3, NumPy 1.26.4, SciPy 1.11.4, Matplotlib | Diseño de filtros, modelo bit-exacto, gráficos, conversión ELF → HEX, resumen de reportes |
| FFmpeg | 6.1.1 | Conversión de las canciones a WAV con metadatos |
| `mkimage` (u-boot-tools) | 2025.10 | `u-boot.scr` a partir de `sd/u-boot.cmd` |
| Ubuntu (VM en VMware Workstation) | 24.04.4 LTS | Entorno de desarrollo |
| Imagen Linux Console de Terasic para DE1-SoC | U-Boot 2013.01.01, kernel 3.12, Poky 8.0 (Yocto 1.3) | Sistema del HPS; se usa sin recompilar |
| PuTTY | — | Consola serie del HPS (115 200 baudios) |
| Git, GitHub, GitHub Desktop, GitHub Projects | — | Ramas, PR, issues y tablero del backlog |

## Scripts y modelos creados por el grupo

| Archivo | Qué hace | Uso |
|---|---|---|
| [`fpga/scripts/build_system.tcl`](../fpga/scripts/build_system.tcl) | Construye el sistema de Platform Designer: Nios V/m, HPS, `audio_proc`, Audio Core, ADC, PIO, buzón, OLED; direcciones e IRQ | `bash fpga/scripts/build_fpga.sh sistema` |
| [`fpga/scripts/build_fpga.sh`](../fpga/scripts/build_fpga.sh) | `sistema`, `compilar` (con resumen de recursos y holguras), `memoria`, `programar`, `rbf`, `potencia`, `todo` | Flujo completo de la FPGA |
| [`fpga/ip/audio_proc/audio_proc_hw.tcl`](../fpga/ip/audio_proc/audio_proc_hw.tcl) | Componente de Platform Designer del módulo propio: interfaces `s0`, `m0` y conduits | Lo carga `build_system.tcl` |
| [`fpga/sim/audio_proc/run_iverilog.sh`](../fpga/sim/audio_proc/run_iverilog.sh), [`run_questa.do`](../fpga/sim/audio_proc/run_questa.do) | Compilan y ejecutan el testbench; `--vcd` guarda las señales | [Verificación aislada](verificacion/audio_proc.md) |
| [`tools/filters.py`](../tools/filters.py) | Diseña y cuantiza los tres FIR; genera `audio_proc_coefs.vh` y la gráfica de respuesta | Antes de compilar si cambian los filtros |
| [`tools/gen_vectors.py`](../tools/gen_vectors.py) | Modelo de referencia bit-exacto de `audio_proc` y vectores de prueba | Entradas y salidas esperadas del testbench |
| [`tools/check_sim.py`](../tools/check_sim.py) | Gráfica de espectros de entrada y salida de la simulación | `docs/img/verificacion_filtros.png` |
| [`tools/diagramas_tiempo.py`](../tools/diagramas_tiempo.py) | Diagramas de tiempo a partir del VCD de la simulación | `docs/img/tiempo_*.png` |
| [`tools/reporte_fpga.py`](../tools/reporte_fpga.py) | Tablas de recursos (sistema y `audio_proc`), holguras y potencia desde los reportes de Quartus | [recursos-potencia.md](recursos-potencia.md) |
| [`tools/elf2hex.py`](../tools/elf2hex.py) | Convierte el ELF del Nios V a Intel HEX con direcciones de palabra para inicializar la RAM | `sw/niosv/build.sh control hex` |
| [`sw/niosv/build.sh`](../sw/niosv/build.sh) | Genera BSP y aplicación del Nios V; descarga por JTAG o genera `ram.hex` | `bash sw/niosv/build.sh control [descargar\|hex]` |
| [`sw/Makefile`](../sw/Makefile) | `test` (pruebas en PC) y `arm` (reproductor del HPS) | `make -C sw test arm` |
| [`tools/gen_test_wavs.py`](../tools/gen_test_wavs.py) | 12 WAV sintéticos a 8, 16 y 44,1 kHz con metadatos | Pruebas de las etapas 1 y 2 |
| [`tools/prepare_music.sh`](../tools/prepare_music.sh) | Convierte canciones a WAV PCM 16 bits con `INAM`, `IART`, `IPRD` | Lo usa `preparar_canciones.sh` |
| [`tools/preparar_canciones.sh`](../tools/preparar_canciones.sh) | Reparte las canciones en 44,1 kHz estéreo, 16 kHz estéreo y 8 kHz mono | Lista de la demostración |
| [`tools/preparar_sd.sh`](../tools/preparar_sd.sh) | Copia a la SD `reproductor.rbf`, `u-boot.scr`, el reproductor, el servicio y las canciones; desactiva servicios | Antes de la demostración |
| [`sd/u-boot.cmd`](../sd/u-boot.cmd), [`sd/iniciar.sh`](../sd/iniciar.sh), [`sd/reproductor.init`](../sd/reproductor.init) | Configuración de la FPGA en U-Boot, espera de `user mode` y lanzamiento del reproductor | Arranque autónomo |

Los scripts de shell se ejecutan con `bash` y los de Python con `python3`, así no dependen del bit de ejecución, que GitHub Desktop en Windows no conserva.

## Modelos y ecuaciones

| Modelo | Ecuación | Dónde se usa |
|---|---|---|
| Diseño de los FIR | `h = firwin(127, fc, ventana Hamming, fs = 48 kHz)`; pasa-bajos 1 kHz, pasa-altos 2 kHz, pasa-banda 300–3400 Hz; fase lineal tipo I | `tools/filters.py` |
| Cuantización Q1.15 | `h_q[k] = clip(round(h[k] · 2^15), −32768, 32767)`; posición 128 en 0 | `tools/filters.py` → RAM de coeficientes |
| FIR en hardware | `y[n] = sat16((Σ_{k=0}^{127} h_q[k] · x[n−k] + 2^14) >> 15)`, acumulador de 40 bits | `audio_proc_fir.v`; reproducido bit a bit por `tools/gen_vectors.py` |
| Volumen | `VOLUME = min(v² / 512, 0x8000)` con `v` el ADC de 12 bits; `z = sat16((y · VOLUME + 2^14) >> 15)` | Nios V (`volume_from_adc`) y `audio_proc_fir.v` |
| Conversión de frecuencia | Paso `Δ = (f_in · 2^32) / 48000`; posición `p` en Q32.32; `y = s0 + ((s1 − s0) · frac16(p)) >> 16` | `sw/src/resampler.c` |
| Duración de una pista | `duración_ms = tramas_data · 1000 / f_muestreo` | `sw/src/wav.c` |
| Tiempo MM:SS | Un segundo cada `FS_HZ` = 48 000 muestras escritas en el Audio Core, en BCD | `audio_proc.v` |
| Presupuesto de ciclos | `50 MHz / 48 kHz = 1041` ciclos por muestra; el motor usa 138 | [Diagramas de tiempo](hardware-audio-proc.md#diagramas-de-tiempo) |
| Margen de la FIFO | `4096 / 48000 = 85,3 ms` | Tamaño de la FIFO ([QA-04](verificacion/sistema.md#memoria-buffers-y-procesador-qa-04)) |
| Latencia de un botón | `(mtime_aplicado − mtime_ISR) / 50` µs, con `mtime` a 50 MHz | Nios V, CTL-02 |
| Tiempo de arranque | Primera línea de `/proc/uptime` al publicar el primer estado | `report_uptime()` en `main_hps.c`, QA-02 |
| Potencia | Estimación sin vectores, tasa de conmutación por defecto del 12,5 %, 25 °C | [recursos-potencia.md](recursos-potencia.md#supuestos) |
