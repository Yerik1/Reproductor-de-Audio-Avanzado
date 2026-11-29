# Análisis de Recursos, Consumo y Herramientas de Ingeniería

Este documento consolida los entregables **5.2.4 Análisis de recursos y consumo** (sección 3.5 de la especificación) y **5.2.5 Herramientas de ingeniería** del proyecto.

---

## 1. Análisis de recursos y consumo (Quartus y PowerPlay)

### Plataforma objetivo y condiciones de reporte
- **Dispositivo:** Intel/Altera Cyclone V SoC `5CSEMA5F31C6` (tarjeta Terasic DE1-SoC).
- **Herramienta:** Intel Quartus Prime Lite `25.1std.0` (Build `1129`) + PowerPlay Power Analyzer (`quartus_pow`).
- **Capacidad del dispositivo:** 32 070 ALMs, 128 280 registros, 4 065 280 bits de memoria embebida en 397 bloques M10K y 87 bloques DSP de precisión variable.
- **Reproducibilidad:** Los reportes se generan en PC sin requerir la placa física conectada:
  ```bash
  export QUARTUS_ROOTDIR=~/altera_lite/25.1std/quartus
  export QSYS_ROOTDIR="$QUARTUS_ROOTDIR/sopc_builder/bin"
  export SOPC_KIT_NIOS2=~/altera_lite/25.1std/nios2eds
  export PATH="$QUARTUS_ROOTDIR/bin:$QSYS_ROOTDIR:~/altera_lite/25.1std/niosv/bin:~/altera_lite/25.1std/riscfree/toolchain/riscv32-unknown-elf/bin:$PATH"
  fpga/scripts/build_fpga.sh compilar
  fpga/scripts/build_fpga.sh reportes
  ```

### Utilización de recursos (Sistema completo vs. `audio_proc_0`)

Extraído directamente de `output_files/reproductor.fit.summary`, `output_files/reproductor.fit.rpt` (*Fitter Resource Utilization by Entity*) y `output_files/reproductor.sta.rpt`:

| Recurso | Sistema completo (`reproductor_top`) | Módulo `audio_proc_0` aislado | Capacidad `5CSEMA5F31C6` |
|---|---|---|---|
| ALMs utilizados (*Logic utilization*) | **4 212 / 32 070 (13 %)** *(6 572 ALUTs)* | **511,8 ALMs** *(1,6 % del chip; 913 ALUTs)* | 32 070 ALMs |
| Registros dedicados (+ I/O) | **5 650** *(5 424 dedicados + 226 I/O)* | **672 registros dedicados** | 128 280 |
| Bits de memoria embebida | **2 292 736 (56 %)** | **143 360 bits (3,5 %)** | 4 065 280 bits |
| Bloques RAM M10K | **286 / 397 (72 %)** | **18 / 397 (4,5 %)** | 397 |
| Bloques DSP | **6 / 87 (7 %)** | **6 / 87 (6,9 %)** *(todos en `u_fir`)* | 87 |
| Pines / PLLs / DLLs | 200 / 457 (44 %) · 1 PLL · 1 DLL | — | 457 pines · 6 PLL · 4 DLL |
| `Fmax` dominio `CLOCK_50` (Slow 1100mV 85C) | **77,72 MHz** (*Setup Slack* = `+7,133 ns`) | — | Objetivo: ≥ 50,0 MHz |

#### Desglose jerárquico de recursos por submódulo (`reproductor.fit.rpt`)

| Entidad | ALMs | ALUTs comb. | Registros | Mem. embebida (bits) | M10K | DSP | Potencia dinámica (`pow.rpt`) |
|---|---|---|---|---|---|---|---|
| `audio_proc:audio_proc_0` (total) | 511,8 | 913 | 672 | 143 360 | 18 | 6 | **11,82 mW** |
| └─ `audio_proc_fifo:u_fifo` | 27,5 | 49 | 27 | 131 072 | 16 | 0 | 2,71 mW |
| └─ `audio_proc_fir:u_fir` | 204,5 | 376 | 211 | 12 288 | 2 | 6 | 7,52 mW |
| └─ Lógica superior (MMIO, maestro, BCD) | 279,8 | 488 | 434 | 0 | 0 | 0 | 1,59 mW |
| `reproductor_soc_cpu:cpu` (Nios V/m + debug) | 1 842,4 | 2 510 | 2 485 | 2 048 | 2 | 0 | 13,95 mW |
| `reproductor_soc_ram:ram` (256 KB Nios V) | 137,0 | 149 | 6 | 2 097 152 | 256 | 0 | **54,86 mW** |
| `reproductor_soc_mm_interconnect_0` | 1 134,3 | 1 967 | 1 246 | 0 | 0 | 0 | 12,70 mW |
| `reproductor_soc_audio:audio` | 170,3 | 316 | 286 | 16 384 | 4 | 0 | 2,53 mW |
| `reproductor_soc_adc:adc` | 138,3 | 249 | 283 | 0 | 0 | 0 | 0,73 mW |
| `reproductor_soc_av_config:av_config` | 116,7 | 180 | 174 | 0 | 0 | 0 | 0,81 mW |
| `reproductor_soc_mailbox:mailbox` (4 KB) | 0,0 | 0 | 0 | 32 768 | 4 | 0 | 0,50 mW |
| `jtag_uart` / `key_pio` / `oled_pio` | 74,0 | 136 | 138 | 1 024 | 2 | 0 | 0,58 mW *(UART)* |

### Estimación de consumo de potencia (`reproductor.pow.summary`)

| Métrica de potencia (PowerPlay Power Analyzer) | Valor estimado |
|---|---|
| Disipación térmica total (*Total Thermal Power Dissipation*) | **718,91 mW** |
| Potencia dinámica térmica del núcleo (*Core Dynamic Thermal Power*) | **228,03 mW** |
| Potencia estática térmica del núcleo (*Core Static Thermal Power*) | **419,59 mW** |
| Potencia térmica de I/O (*I/O Thermal Power Dissipation*) | **71,29 mW** |
| Nivel de confianza (*Power Estimation Confidence*) | *Low* *(estimación vectorless sin archivo `.vcd`)* |

### Efecto de las decisiones de partición HW/SW sobre recursos y consumo

1. **FIR secuencial vs. FIR paralelo en FPGA:** Un filtro FIR directo paralelo de 127 *taps* en estéreo requeriría al menos 254 multiplicadores simultáneos, excediendo casi por 3× los 87 bloques DSP disponibles en el `5CSEMA5F31C6`. Al multiplexar en el tiempo el motor MAC de `u_fir` durante 128 ciclos a 50 MHz, el diseño completo utiliza apenas **6 bloques DSP (7 %)** —2 dedicados al lazo MAC estéreo y 4 inferidos por la etapa de volumen `16 × 33` bits— y **204,5 ALMs** para implementar los tres filtros (LPF, HPF, BPF) más control de ganancia y saturación. Su potencia dinámica combinada en PowerPlay es de apenas **7,52 mW** (`5,76 mW` en bloques DSP en todo el chip), ocupando solo el `13 %` del tiempo disponible entre muestras a 48 kHz (`135 / 1041` ciclos) y logrando una `Fmax` de **77,72 MHz** (`+7,133 ns` de holgura respecto a 50 MHz).
2. **Impacto dominante de la RAM del Nios V/m sobre los bloques M10K y la potencia:** El desglose por entidad demuestra que `ram` (256 KB on-chip del Nios V/m) consume **256 de los 286 bloques M10K (89,5 % de toda la memoria embebida utilizada)** y **54,86 mW** de potencia dinámica (4,6× más potencia que todo `audio_proc_0` completo, que disipa **11,82 mW**). Aunque el binario `control` ocupa `108,54 KB` (`117 656` de `262 144` B = `44,9 %` en `ram.hex`, dejando `141,10 KB` para pila y *heap*), este dato cuantitativo justifica directamente dos decisiones de partición: (a) descartar un *framebuffer* VGA en FPGA (los 111 M10K restantes dejan margen ajustado y elevarían la potencia de memoria), optando por la pantalla OLED SSD1306 por I2C con memoria de imagen dentro de la RAM del Nios V; y (b) delegar la gestión de microSD, el parseo WAV y el remuestreo Q32.32 al HPS con DDR3 externa, evitando duplicar lógica ni memoria en la FPGA.
3. **Interconexión Avalon-MM y soft-core:** El procesador `cpu` (Nios V/m + módulo de depuración) y `mm_interconnect_0` representan conjuntamente el **70,7 % de los ALMs** del sistema (`1 842,4 + 1 134,3 = 2 976,7` de `4 212` ALMs), mientras el acelerador personalizado `audio_proc_0` aporta solo `511,8` ALMs (`12,2 %` del diseño / `1,6 %` del chip).

---

## 2. Herramientas de ingeniería, modelos y automatización

### Herramientas EDA, compilación y verificación utilizadas

| Categoría | Herramienta | Función en el proyecto |
|---|---|---|
| Síntesis, P&R y potencia | Intel Quartus Prime Lite 25.1std | Compilación de RTL/Platform Designer (`quartus_sh`), recarga de memoria (`quartus_cdb`/`quartus_asm`), `quartus_pow` y generación de `.rbf` (`quartus_cpf`). |
| Integración SoC | Platform Designer (`qsys-script`, `qsys-generate`) | Generación programática del sistema `reproductor_soc.qsys` y sus interconexiones Avalon-MM e IRQ desde `fpga/scripts/build_system.tcl`. |
| Simulación RTL | Icarus Verilog (`iverilog`/`vvp`) y Questa Sim | Verificación funcional aislada y de protocolo Avalon-MM de `audio_proc` (`fpga/sim/audio_proc/`). |
| Toolchain RISC-V | Nios V (`niosv-bsp`, `niosv-app`, `riscv32-unknown-elf-gcc`) | Generación de BSP mínimo (solo para `alt_ic_isr_register`) y compilación bare-metal de `control` y `bringup`. |
| Toolchain ARM Linux | `arm-linux-gnueabihf-gcc` (`-static`) | Compilación cruzada del binario estático `reproductor` para el HPS sin dependencias de bibliotecas compartidas en la imagen. |
| Audio e imagen SD | `ffmpeg`, `mkimage` (`u-boot-tools`), `dd` | Conversión de pistas a WAV PCM 16 bits con metadatos `LIST/INFO` y compilación del script `u-boot.scr`. |
| Documentación | Python 3 (`numpy`, `scipy`, `matplotlib`), LaTeX (`IEEEtran`) | Síntesis de coeficientes, verificación espectral FFT y generación del artículo técnico en `docs/paper/`. |

### Modelos matemáticos, ecuaciones y scripts creados por el equipo

1. **Síntesis de filtros FIR y cuantización Q1.15 ([`tools/filters.py`](../tools/filters.py)):**
   - Diseña tres filtros de fase lineal Tipo I ($N_{\text{taps}} = 127$, orden par para admitir pasa-altos sin atenuación en Nyquist) mediante el método de ventana de Hamming a $f_s = 48\text{ kHz}$:
     $$h_{\text{ideal}}[n] \cdot w_{\text{Hamming}}[n], \quad w[n] = 0{,}54 - 0{,}46\cos\left(\frac{2\pi n}{N_{\text{taps}}-1}\right)$$
   - Cuantiza cada coeficiente al formato con signo Q1.15: $h_q[n] = \operatorname{clip}(\operatorname{round}(h[n]\cdot 2^{15}), -32768, 32767)$, exportando `fpga/ip/audio_proc/audio_proc_coefs.vh` (4 bancos × 128 posiciones) y la gráfica de respuesta en frecuencia `docs/img/filtros_respuesta.png`.
2. **Modelo de referencia bit-exacto y verificación FFT ([`tools/gen_vectors.py`](../tools/gen_vectors.py), [`tools/check_sim.py`](../tools/check_sim.py)):**
   - Modela exactamente la aritmética entera de `audio_proc_fir`:
     $$y[n] = \operatorname{sat}_{16}\!\left(\left\lfloor \frac{\left(\sum_{k=0}^{127} h_q[k]\,x[n-k]\right) + 2^{14}}{2^{15}} \right\rfloor\right), \quad z[n] = \operatorname{sat}_{16}\!\left(\left\lfloor \frac{y[n]\cdot V + 2^{14}}{2^{15}} \right\rfloor\right)$$
   - Genera 9 pares de vectores estímulo/esperado (`stim_0..8.hex`, `exp_0..8.hex`) cubriendo bypass, LPF/HPF/BPF, volumen 50 %, saturación por volumen 2,0×, saturación por sobreoscilación, selección por switches y reprogramación dinámica por `COEF_ADDR`/`COEF_DATA`. `check_sim.py` calcula la FFT con ventana de Hann sobre la salida de simulación (`out_k.hex`), valida coincidencia bit a bit y produce `docs/img/verificacion_filtros.png`.
3. **Remuestreo lineal en punto fijo Q32.32 ([`sw/src/resampler.c`](../sw/src/resampler.c)):**
   - Mantiene un paso de fase $\Delta = \lfloor (f_{\text{in}} \cdot 2^{32}) / f_{\text{out}} \rfloor$ y calcula cada muestra de salida por interpolación lineal sin punto flotante:
     $$y = s_0 + \left\lfloor \frac{(s_1 - s_0)\cdot (\text{pos} \gg 16)}{2^{16}} \right\rfloor$$
4. **Curva perceptual cuadrática de volumen ([`sw/niosv/control/main.c`](../sw/niosv/control/main.c)):**
   - Convierte la lectura de 12 bits del ADC ($v \in [0, 4095]$) en ganancia Q1.15 mediante $G(v) = \min\!\left(\lfloor v^2 / 512 \rfloor,\, \text{0x8000}\right)$, logrando máxima resolución auditiva a volúmenes bajos y ganancia máxima `0x7FF0` ($0{,}9995$) sin recorte.
5. **Conversor ELF → Intel HEX de 32 bits y recarga rápida ([`tools/elf2hex.py`](../tools/elf2hex.py), [`fpga/scripts/build_fpga.sh`](../fpga/scripts/build_fpga.sh)):**
   - Extrae únicamente los segmentos `PT_LOAD` del ELF de 32 bits del Nios V y genera registros Intel HEX por palabra de 32 bits en el formato esperado por `altera_avalon_onchip_memory2` (`ram.hex`). Combinado con `build_fpga.sh memoria` (`quartus_cdb --update_mif` + `quartus_asm`), permite actualizar el firmware del Nios V dentro del bitstream en segundos sin re-sintetizar el proyecto.
6. **Automatización del SoC, catálogo WAV y arranque en microSD ([`fpga/scripts/build_system.tcl`](../fpga/scripts/build_system.tcl), [`tools/gen_test_wavs.py`](../tools/gen_test_wavs.py), [`tools/preparar_canciones.sh`](../tools/preparar_canciones.sh), [`tools/preparar_sd.sh`](../tools/preparar_sd.sh)):**
   - Permiten reconstruir desde cero el sistema Platform Designer, sintetizar pistas WAV multitasas (`8`, `16` y `44,1 kHz`) con metadatos `LIST/INFO`, y aprovisionar la microSD con `u-boot.scr`, `reproductor.rbf`, servicio de arranque `/etc/init.d/reproductor` y desactivación selectiva de demonios innecesarios de red/web para arrancar en menos de 5 segundos.
