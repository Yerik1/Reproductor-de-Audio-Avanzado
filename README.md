# Co-diseño Hardware/Software de SoC con Hardware Personalizado para Reproductor de Audio Avanzado

Proyecto II de **CE-1113 Sistemas Empotrados**, Escuela de Ingeniería en Computadores, Instituto Tecnológico de Costa Rica. Reproductor de audio autónomo sobre la tarjeta **Terasic DE1-SoC** (`5CSEMA5F31C6`): el HPS (ARM Cortex-A9 con Linux mínimo) lee canciones WAV desde la microSD, convierte las frecuencias de muestreo a 48 kHz en punto fijo Q32.32 y envía las muestras a un módulo de hardware personalizado en la FPGA (`audio_proc`), el cual almacena en FIFO, aplica filtros FIR de 127 *taps* y volumen en tiempo real, lleva el tiempo de reproducción (`MM:SS`) en los displays de 7 segmentos y alimenta al Audio Core del códec WM8731. Un procesador *soft-core* **Nios V/m** en *bare metal* atiende los botones por interrupción, lee el potenciómetro por ADC y controla una pantalla OLED SSD1306 por I2C. La placa arranca de forma autónoma desde la microSD en menos de 5 segundos.

**Equipo:** Gabriel Bolaños Barboza, Yerik Chaves Serrano, Emmanuel Esquivel Chavarría y Sergio Marín Zuñiga
**Flujo de trabajo:** [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) · **Planificación y seguimiento:** [Issues](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/issues) · [Projects](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/projects) · **Paper técnico:** [Paper IEEE (PDF)](docs/paper/paper_reproductor_audio.pdf)

---

## Documentación técnica

| Documento | Contenido |
|---|---|
| [docs/paper/paper_reproductor_audio.pdf](docs/paper/paper_reproductor_audio.pdf) | Artículo técnico en formato IEEE (`main.tex`): metodología de diseño, *trade-offs*, `audio_proc`, software, herramientas y resultados |
| [docs/arquitectura.md](docs/arquitectura.md) | Metodología de co-diseño, análisis de *trade-offs*, partición HW/SW e integración por etapas |
| [docs/mapa-registros.md](docs/mapa-registros.md) | Arquitectura interna de `audio_proc`, aritmética Q1.15, temporización, mapa de memoria y registros |
| [docs/diseno-software.md](docs/diseno-software.md) | Diseño del software (HPS y Nios V), referencia de APIs, buzón, máquina de estados y checklist de requisitos |
| [docs/recursos-y-herramientas.md](docs/recursos-y-herramientas.md) | Análisis de recursos y consumo PowerPlay, modelos matemáticos y scripts de ingeniería |
| [docs/verificacion/audio_proc.md](docs/verificacion/audio_proc.md) | Verificación aislada pre-integración del módulo `audio_proc` (9 casos, 90 aserciones) |

---

## Arquitectura del sistema

### Arquitectura de hardware (SoC heterogéneo)

```mermaid
flowchart LR
    SD[("microSD")] --> HPS["HPS: ARM Cortex-A9 (Linux mínimo)"]
    HPS -- "Puente LW: muestras 32b" --> AP["audio_proc<br/>FIFO 4096x32 · FIR Q1.15 · Vol · MM:SS"]
    AP -- "Avalon-MM m0" --> AC["Audio Core (48 kHz)"] --> OUT(("LINE OUT"))
    SW[["SW1..0"]] --> AP --> HEX[["HEX5..0"]]
    KEY[["KEY3..0"]] -- "IRQ 2" --> NV["Nios V/m (bare metal)"]
    POT[["Potenciómetro"]] --> ADC["ADC AD7928"] --> NV
    NV -- "VOLUME" --> AP
    NV -- "I2C (oled_pio)" --> OLED[["OLED SSD1306 128x64"]]
    HPS <-- "Buzón 4 KB (0xFF210000)" --> NV
```

### Arquitectura de software y comunicación

```mermaid
flowchart TB
    subgraph HPS["HPS Linux: sw/src/main_hps.c"]
        CAT["catalog + wav<br/>RIFF/WAV + LIST/INFO"] --> PL["player (FSM)<br/>Detenido / Reproduciendo / Pausado"]
        RS["resampler (Q32.32)<br/>8/16/44.1 → 48 kHz"] --> PL
        TXT["texto (UTF-8 → ASCII)"] --> MBX_H["mailbox (HPS)<br/>seq par/impar + heartbeat"]
        PL --> AOUT["audio_out_t (mmap /dev/mem)"]
    end
    subgraph NV["Nios V/m bare metal: sw/niosv/control/main.c"]
        ISR["key_isr (alt_ic_isr_register)"] --> MBX_N["mailbox (Nios V)<br/>cola SPSC de comandos"]
        ADC_SW["Lectura ADC CH0<br/>curva cuadrática v²/512"] --> AP_REG["Punteros directos REG()"]
        UI["ui (framebuffer 8x128)<br/>+ fuente 5x7"] --> OLED_SW["oled (I2C open-drain)"]
        CON["consola (JTAG UART no bloqueante)"]
    end
    MBX_H <--> MBX_N
    AOUT --> AP_HW["audio_proc_0 (0xFF200000)"]
    AP_REG --> AP_HW
```

---

## Mapa de memoria e interfaz de `audio_proc`

### Mapa de memoria unificado del SoC

Todas las direcciones son idénticas desde el Nios V/m y desde el puente Lightweight HPS-to-FPGA (base `0xFF200000`).

| Componente | Dirección base | Tamaño | Maestros | IRQ Nios V | Función |
|---|---|---|---|---|---|
| `ram` | `0x00000000` | 256 KB | Nios V | — | Programa/datos del Nios V (`ram.hex` en bitstream) |
| `cpu.dm_agent` | `0x0A000000` | — | Nios V | — | Depuración JTAG |
| `audio_proc_0` | `0xFF200000` | 64 B | Nios V, HPS | — | FIFO, banco FIR, volumen, `TIME`, `HEX5..0` |
| `key_pio` | `0xFF200050` | 16 B | Nios V | 2 | Botones `KEY3..0` (flanco de subida de `~KEY`) |
| `oled_pio` | `0xFF200060` | 16 B | Nios V | — | I2C SSD1306 en colector abierto (`GPIO_0[1:0]`) |
| `jtag_uart` | `0xFF201000` | 8 B | Nios V | 8 | Consola de depuración |
| `cpu.timer_sw_agent` | `0xFF202100` | 16 B | Nios V | — | `mtime`, `mtimecmp`, `msip` |
| `av_config` | `0xFF203000` | 16 B | Nios V | — | Configuración I2C del códec WM8731 (48 kHz) |
| `audio` | `0xFF203040` | 16 B | Nios V, `audio_proc_0.m0` | — | Audio Core (modo memory-mapped, 32 bits) |
| `adc` | `0xFF204000` | 32 B | Nios V | — | ADC de 8 canales (potenciómetro en CH0) |
| `mailbox` | `0xFF210000` | 4 KB | Nios V, HPS | — | Buzón compartido HPS ↔ Nios V (`mailbox_t`) |

### Interfaz del módulo personalizado `audio_proc`

- **Puerto esclavo Avalon-MM (`s0`):** Ancho de 32 bits, latencia fija de lectura de 1 ciclo, escritura en 0 estados de espera.
- **Puerto maestro Avalon-MM (`m0`):** Conectado al Audio Core (`waitrequest` habilitado); consulta `FIFOSPACE` y escribe pares atómicos `LEFTDATA` / `RIGHTDATA`.
- **Conduits:** Entrada `coe_sw[1:0]` (`SW1..SW0`, sincronizada con 2 flip-flops) y salidas activas en bajo `coe_hex0..coe_hex5` (`HEX3..0` muestran `MM:SS`, `HEX5..4` muestran la pista).

| Offset | Registro | Acceso | Descripción resumida |
|---|---|---|---|
| `0x00` | `ID` | RO | Identificador fijo `0x41554450` (`"AUDP"`) |
| `0x04` | `CTRL` | RW | `[0] RUN`, `[1] FLUSH`, `[2] TIME_CLR`, `[3] SEL_SRC`, `[5:4] FILTER`, `[8] HEX_EN` |
| `0x08` | `STATUS` | RO | `[1:0]` filtro activo, `[2]` FIFO vacía, `[3]` llena, `[4] RUN`, `[5]` ocupado, `[9:8] SW` |
| `0x0C` | `FIFO_SPACE` | RO | Posiciones libres en la FIFO (`0..4096`) |
| `0x10` | `DATA` | WO | Muestra estéreo PCM 16 bits: `[31:16]` izquierda, `[15:0]` derecha |
| `0x14` | `VOLUME` | RW | Ganancia Q1.15 sin signo (`0x8000` = 1,0) |
| `0x18` / `0x1C` | `PLAYED` / `TIME` | RO | Muestras escritas al Audio Core / tiempo en BCD `MMSS` |
| `0x20` | `TRACK` | RW | Número de pista en `HEX5..4` (`0` apaga ambos) |
| `0x24` / `0x30` | `UNDERRUN` / `OVERFLOW` | RO | Contadores de subdesbordamiento y desbordamiento de FIFO |
| `0x28` / `0x2C` | `COEF_ADDR` / `COEF_DATA` | RW / WO | Programación de coeficientes Q1.15 (`{banco[1:0], tap[6:0]}`) con autoincremento |
| `0x34` | `FIFO_DEPTH` | RO | Profundidad de la FIFO (`4096`) |

Selección de filtros mediante `SW1..SW0` (`SEL_SRC = 0`): `00` Bypass, `01` Pasa-bajos FIR 1 kHz, `10` Pasa-altos FIR 2 kHz, `11` Pasa-banda FIR 300–3400 Hz (127 *taps*, ventana Hamming).

---

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `fpga/ip/audio_proc/` | RTL del módulo personalizado (`audio_proc.v`, `audio_proc_fir.v`, `audio_proc_fifo.v`, `audio_proc_coefs.vh`) y descriptor `audio_proc_hw.tcl` |
| `fpga/sim/audio_proc/` | Testbench autoverificable, vectores de prueba y scripts para Icarus Verilog y Questa |
| `fpga/scripts/` | Generación del sistema Platform Designer (`build_system.tcl`) y flujo Quartus (`build_fpga.sh`) |
| `fpga/quartus/` | Proyecto de Quartus (`reproductor.qpf`, `.qsf`, `.sdc`, `reproductor_top.v`) |
| `sw/src/`, `sw/tests/` | Software del HPS en C y suite de 87 verificaciones unitarias en host |
| `sw/niosv/` | Aplicaciones *bare metal* del Nios V/m (`control` y `bringup`) |
| `sd/` | Archivos de arranque autónomo en microSD (`u-boot.cmd`, `iniciar.sh`, `reproductor.init`) |
| `tools/` | Diseño de filtros, modelo bit-exacto, `elf2hex.py` y scripts de preparación de canciones/SD |
| `docs/` | Documentación de diseño, mapa de registros, evidencias y paper IEEE en `docs/paper/` |

---

## Configuración del entorno de desarrollo

### Dependencias requeridas

- **FPGA y Nios V:** Intel Quartus Prime Lite **25.1std** (soporte Cyclone V, Platform Designer, PowerPlay, Nios V/RiscFree y Questa Intel FPGA Edition) + núcleos de [fpgacademy/IP_Cores](https://github.com/fpgacademy/IP_Cores) instalados en `<quartus>/ip/`.
- **Simulación RTL alternativa y pruebas C:** `iverilog` (Icarus Verilog), `gcc` nativo y compilador cruzado `gcc-arm-linux-gnueabihf` para el binario estático del HPS.
- **Audio, arranque y documentación:** `python3` (`numpy`, `scipy`, `matplotlib`), `ffmpeg`, `u-boot-tools` (`mkimage`), y TeX Live (`latexmk`, `pdflatex`, `IEEEtran`, `tikz-timing`) para el paper.

Ejemplo de instalación de herramientas de host en Ubuntu/Debian:

```bash
sudo apt update
sudo apt install -y build-essential gcc-arm-linux-gnueabihf iverilog \
    python3-numpy python3-scipy python3-matplotlib ffmpeg u-boot-tools texlive-full
```

Configurar las variables y rutas de Quartus/Nios V en la terminal antes de compilar la FPGA o el firmware RISC-V (ajustar `~/altera_lite/25.1std` si se instaló en otra ruta):

```bash
export QUARTUS_ROOTDIR=~/altera_lite/25.1std/quartus
export QSYS_ROOTDIR="$QUARTUS_ROOTDIR/sopc_builder/bin"
export SOPC_KIT_NIOS2=~/altera_lite/25.1std/nios2eds
export PATH="$QUARTUS_ROOTDIR/bin:$QSYS_ROOTDIR:~/altera_lite/25.1std/niosv/bin:~/altera_lite/25.1std/riscfree/toolchain/riscv32-unknown-elf/bin:$PATH"
```

---

## Compilación, verificación y generación de reportes

### 1. Verificación aislada del módulo `audio_proc`

```bash
cd fpga/sim/audio_proc && ./run_iverilog.sh
# O con Questa: vsim -c -do run_questa.do
python3 tools/check_sim.py
```

### 2. Software del HPS y pruebas unitarias en host

```bash
make -C sw test     # ejecuta las 87 verificaciones unitarias en PC
make -C sw arm      # genera el binario estático sw/build-arm/reproductor
```

Preparación de pistas WAV PCM 16 bits con metadatos `LIST/INFO`:

```bash
python3 tools/gen_test_wavs.py sd_prueba            # 12 pistas sintéticas a 8, 16 y 44,1 kHz
tools/preparar_canciones.sh musica/ sd_final        # convierte canciones reales a 44,1 / 16 / 8 kHz
```

### 3. Sistema Platform Designer, Nios V, FPGA y reportes

El programa `control` del Nios V queda embebido dentro del bitstream (`fpga/quartus/ram.hex`), por lo que se compila antes del ensamblado final de la FPGA:

```bash
fpga/scripts/build_fpga.sh sistema        # genera reproductor_soc.qsys y Verilog desde build_system.tcl
sw/niosv/build.sh control hex             # compila el firmware del Nios V y genera ram.hex
fpga/scripts/build_fpga.sh compilar       # compila en Quartus (o "memoria" si solo cambió ram.hex)
fpga/scripts/build_fpga.sh reportes       # corre PowerPlay y resume recursos/potencia en logs/
fpga/scripts/build_fpga.sh rbf            # genera output_files/reproductor.rbf comprimido para U-Boot
fpga/scripts/build_fpga.sh programar      # programa la FPGA por JTAG (opcional en depuración)
```

`fpga/scripts/build_fpga.sh todo` ejecuta `sistema`, `control hex`, `compilar`, `rbf` y `programar`. Para depurar el Nios V sin recompilar la FPGA: `sw/niosv/build.sh control descargar`.

### 4. Compilación del Paper IEEE en LaTeX

```bash
make -C docs/paper pdf    # genera docs/paper/paper_reproductor_audio.pdf
```

---

## Preparar la microSD y ejecutar en la placa

Imagen base: Linux Console de Terasic para la DE1-SoC (`DE1_SoC_SD.img`, kernel 3.12).

```bash
unzip -p DE1_SoC_SD.zip DE1_SoC_SD.img | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
make -C sw arm
tools/preparar_canciones.sh canciones.zip sd_final
sudo tools/preparar_sd.sh /dev/sdX sd_final
```

`preparar_sd.sh` copia `reproductor.rbf` y `u-boot.scr` en la partición FAT (U-Boot configura la FPGA antes del kernel, sin espera de consola), instala `/home/root/reproductor` y el servicio `/etc/init.d/reproductor`, y mueve a `/etc/rc-desactivados` los servicios de red, SSH, servidor web y demostración que retrasan el arranque.

### Ejecución y conexiones físicas

Con la microSD insertada y `SW10` en **MSEL = `01010`** (interruptores 1 ON, 2 OFF, 3 ON, 4 OFF, 5 ON), al encender la tarjeta U-Boot configura la FPGA, la OLED muestra `"Iniciando el HPS..."` y en ~4,6 segundos inicia la pista 1. Por consola serie UART-to-USB (115200 baudios, usuario `root`), `/etc/init.d/reproductor stop|start` detiene o reinicia el servicio.

- **Botones:** `KEY3` anterior, `KEY2` stop, `KEY1` reproducir/pausa, `KEY0` siguiente.
- **Filtros:** `SW1..SW0` (`00` Bypass, `01` LPF 1 kHz, `10` HPF 2 kHz, `11` BPF 300–3400 Hz).
- **Audio:** Salida por `LINE OUT` (conector verde).

| Periférico | Header DE1-SoC | Pines |
|---|---|---|
| Potenciómetro (volumen) | ADC (`2x5`) | `1` VCC5, `2` ADC_IN0 (cursor), `10` GND |
| Pantalla OLED SSD1306 | GPIO 0 (`2x20`) | `1` SDA (`PIN_AC18`), `2` SCL (`PIN_Y17`), `29` 3,3 V, `30` GND |

---

## Evidencias de filtros digitales y resultados relevantes

### Respuesta en frecuencia y verificación RTL bit-exacta

La verificación aislada en Icarus Verilog y Questa superó **90 verificaciones** en **9 escenarios** (0 fallas, 0 errores de protocolo Avalon-MM) con coincidencia **bit a bit en las 9216 muestras** frente al modelo de referencia en Python, incluyendo prueba negativa sin término de redondeo (`RESULTADO: FAIL` en 8 de 9 casos).

![Respuesta de los filtros](docs/img/filtros_respuesta.png)

![Espectros de entrada y salida en simulación RTL](docs/img/verificacion_filtros.png)

### Resultados consolidados del proyecto

| Métrica | Resultado medido / verificado | Requisito |
|---|---|---|
| Arranque autónomo desde microSD (promedio de 4 corridas) | **4,54 s** (2,27 s U-Boot + 2,27 s kernel) | < 10 s |
| Latencia de cambio de filtro (`SW1..0` / `CTRL`) | **20,83 µs** (1 muestra a 48 kHz) | < 100 ms |
| Pruebas automatizadas en host (`make -C sw test`) | **87 / 87** verificaciones aprobadas | — |
| Verificación RTL pre-integración (`audio_proc`) | **90 / 90** checks, **9216** muestras bit-exactas | Obligatorio (3.2) |
| Lógica y registros FPGA (`5CSEMA5F31C6`) | **4 212 / 32 070 ALMs (13 %)**, **5 650** registros, `Fmax = 77,72 MHz` | `reproductor.fit.summary` / `.sta.rpt` |
| Memoria embebida y DSPs en FPGA | **2 292 736 bits (56 %)**, **286 / 397 M10K (72 %)**, **6 / 87 DSP (7 %)** | Reporte Quartus |
| Módulo `audio_proc_0` aislado | **511,8 ALMs (1,6 %)**, **672 regs**, **18 M10K**, **6 DSP** (2 MAC + vol.) | `reproductor.fit.rpt` |
| Consumo estimado PowerPlay (`quartus_pow`) | **718,91 mW** total (**228,03 mW** dinámico, **419,59 mW** estático, **71,29 mW** I/O) | [docs/recursos-y-herramientas.md](docs/recursos-y-herramientas.md) |

### Capturas en placa y video demostrativo

> Espacio reservado para adjuntar la evidencia audiovisual capturada sobre la tarjeta DE1-SoC física:
> - **Fotografía del montaje completo (DE1-SoC + OLED + potenciómetro + 7 segmentos):** `docs/img/placa_general.jpg` *(pendiente de captura)*
> - **Detalle de pantalla OLED y displays `HEX5..0` en reproducción:** `docs/img/oled_reproduciendo.jpg` *(pendiente de captura)*
> - **Video demostrativo completo (arranque autónomo, filtros, botones y volumen):** `[Enlace al video demostrativo]` *(pendiente de enlace)*
