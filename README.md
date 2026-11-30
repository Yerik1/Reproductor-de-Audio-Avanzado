# Co-diseño Hardware/Software de SoC con Hardware Personalizado para Reproductor de Audio Avanzado

Proyecto II de CE-1113 Sistemas Empotrados, Instituto Tecnológico de Costa Rica. Reproductor de audio sobre la DE1-SoC:
- **HPS:** un ARM Cortex-A9 con Linux mínimo lee canciones WAV de la microSD y envía las muestras a un módulo de hardware propio en la FPGA (`audio_proc`).
- **`audio_proc`:** aplica filtros FIR y volumen, lleva el tiempo de reproducción en los displays de 7 segmentos y escribe en el Audio Core del codec WM8731.
- **Nios V/m:** en bare metal, atiende los botones por interrupción, el volumen y una pantalla OLED por I2C.
- **Arranque:** la placa arranca sola desde la microSD en unos 7 s.

**Equipo:** Gabriel Bolaños Barboza, Yerik Chaves Serrano, Emmanuel Esquivel Chavarría y Sergio Marín Zuñiga · **Flujo de trabajo:** [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) · **Planificación:** [Issues](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/issues) · [Projects](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/projects) · **Paper técnico:** [Artículo IEEE (PDF)](docs/paper/paper_reproductor_audio.pdf)

## Documentación

| Documento | Contenido |
|---|---|
| [Artículo técnico IEEE (PDF)](docs/paper/paper_reproductor_audio.pdf) | Síntesis formal en formato IEEE del diseño, metodología, módulo propio, software, herramientas y resultados (`docs/paper/main.tex`) |
| [Metodología de diseño](docs/metodologia.md) | Análisis, investigación, propuestas comparadas y justificación del co-diseño |
| [Arquitectura y partición](docs/arquitectura.md) | Qué va en hardware y qué en software, y por qué |
| [Diseño de software](docs/diseno-software.md) | Programas, API de los módulos, máquina de estados, buzón, pantalla, arranque, restricciones del profesor |
| [Requisitos y cumplimiento](docs/requisitos.md) | Lista de chequeo de la especificación y del profesor, con evidencia |
| [Hardware personalizado](docs/hardware-audio-proc.md) | Diagrama de bloques, interfaces, datapath, máquinas de estados y diagramas de tiempo de `audio_proc` |
| [Mapa de memoria y registros](docs/mapa-registros.md) | Direcciones del sistema, registros de `audio_proc` y secuencias de software |
| [Recursos y potencia](docs/recursos-potencia.md) | Reportes de Quartus del sistema y de `audio_proc`, Power Analyzer y análisis de la partición |
| [Herramientas](docs/herramientas.md) | Herramientas y versiones, scripts, modelos y ecuaciones |
| [Verificación de `audio_proc`](docs/verificacion/audio_proc.md) | Testbench aislado, casos y resultados |
| [Validación en la placa](docs/verificacion/sistema.md) | Arranque, latencia, estabilidad, memoria y fallas corregidas |
| [Demostración](docs/demo.md) | Guion y checklist de entrega |

## Arquitectura

### Hardware

```mermaid
flowchart LR
    SD[("microSD")] --> HPS["HPS: reproductor"]
    HPS -- "muestras por el puente LW" --> AP["audio_proc<br/>FIFO · FIR · volumen · tiempo"]
    AP -- "Avalon-MM" --> AC["Audio Core"] --> OUT(("LINE OUT"))
    SW[["SW1..0"]] --> AP --> HEX[["HEX5..0"]]
    KEY[["KEY3..0"]] -- "IRQ" --> NV["Nios V/m"]
    POT[["Potenciómetro"]] --> ADC["ADC"] --> NV
    NV -- "volumen" --> AP
    NV -- "I2C" --> OLED[["OLED SSD1306"]]
    HPS <-- "buzón" --> NV
```

### Software

```mermaid
flowchart LR
    subgraph HPS["HPS: reproductor (Linux, C)"]
        CAT["catalog<br/>lista de WAV"] --> PL["player<br/>máquina de estados"]
        WAV["wav<br/>formato y metadatos"] --> CAT
        PL --> RS["resampler<br/>8/16/44,1 → 48 kHz"]
        RS --> OUTH["audio_out<br/>registros de audio_proc"]
        PL --> TX["texto<br/>metadatos a ASCII"]
    end
    subgraph NIOS["Nios V: control (bare metal, C)"]
        ISR["ISR de botones"] --> LOOP["lazo principal"]
        LOOP --> UI["ui + oled<br/>pantalla"]
        LOOP --> VOL["volumen<br/>desde el ADC"]
        LOOP --> CON["consola<br/>JTAG UART"]
    end
    TX -- "estado" --> MBX[("buzón<br/>4 KB")]
    MBX -- "estado" --> LOOP
    LOOP -- "comandos" --> MBX
    MBX -- "comandos" --> PL
```

### Mapa de memoria e interfaz del módulo propio

| Componente | Dirección | Tamaño | Maestros | Función |
|---|---|---|---|---|
| `ram` | `0x00000000` | 256 KB | Nios V | Programa del Nios V (inicializada en el bitstream con `ram.hex`) |
| `cpu.dm_agent` | `0x0A000000` | — | Nios V | Módulo de depuración JTAG del Nios V |
| `audio_proc_0` | `0xFF200000` | 64 B | Nios V, HPS | Módulo propio: FIFO 4096×32, filtros FIR, volumen, `TIME` y 7 segmentos |
| `key_pio` | `0xFF200050` | 16 B | Nios V | KEY3..KEY0 con IRQ 2 |
| `oled_pio` | `0xFF200060` | 16 B | Nios V | I2C en colector abierto para la pantalla OLED (`GPIO_0[1:0]`) |
| `jtag_uart` | `0xFF201000` | 8 B | Nios V | Consola del Nios V (IRQ 8) |
| `cpu.timer_sw_agent` | `0xFF202100` | 16 B | Nios V | `mtime`, `mtimecmp` y `msip` |
| `av_config` | `0xFF203000` | 16 B | Nios V | Configuración I2C del códec WM8731 (48 kHz, 32 bits) |
| `audio` | `0xFF203040` | 16 B | Nios V, `audio_proc_0.m0` | Audio Core (modo memory-mapped) |
| `adc` | `0xFF204000` | 32 B | Nios V | Controlador ADC AD7928 (potenciómetro en CH0) |
| `mailbox` | `0xFF210000` | 4 KB | Nios V, HPS | Buzón compartido HPS ↔ Nios V |

El HPS ve `audio_proc_0` y `mailbox` en los offsets `0x00000` y `0x10000` del puente LW (`0xFF200000`).

**Interfaces de `audio_proc`:** esclavo Avalon-MM `s0` de 32 bits (latencia de lectura de 1 ciclo, sin `waitrequest`), maestro Avalon-MM `m0` con `waitrequest` hacia el Audio Core, entrada conduit `coe_sw[1:0]` (sincronizada con 2 flip-flops) y salidas conduit activas en bajo `coe_hex0..coe_hex5`.

| Offset | Registro | Acceso | Descripción resumida |
|---|---|---|---|
| `0x00` | `ID` | RO | Identificador fijo `0x41554450` (`"AUDP"`) |
| `0x04` | `CTRL` | RW | `[0] RUN`, `[1] FLUSH`, `[2] TIME_CLR`, `[3] SEL_SRC`, `[5:4] FILTER`, `[8] HEX_EN` |
| `0x08` | `STATUS` | RO | `[1:0]` filtro activo, `[2]` FIFO vacía, `[3]` llena, `[4] RUN`, `[5]` ocupado, `[9:8] SW` |
| `0x0C` | `FIFO_SPACE` | RO | Posiciones libres en la FIFO (`0..4096`) |
| `0x10` | `DATA` | WO | Muestra estéreo PCM 16 bits: `[31:16]` izquierda, `[15:0]` derecha |
| `0x14` | `VOLUME` | RW | Ganancia Q1.15 sin signo (`0x8000` = 1,0) |
| `0x18` / `0x1C` | `PLAYED` / `TIME` | RO | Muestras escritas en el Audio Core / tiempo BCD `MMSS` |
| `0x20` | `TRACK` | RW | Número de pista en `HEX5..4` (`0` apaga ambos) |
| `0x24` / `0x30` | `UNDERRUN` / `OVERFLOW` | RO | Contadores de subdesbordamiento y desbordamiento de FIFO |
| `0x28` / `0x2C` | `COEF_ADDR` / `COEF_DATA` | RW / WO | Programación en caliente Q1.15 (`{banco[1:0], tap[6:0]}`) con autoincremento |
| `0x34` | `FIFO_DEPTH` | RO | Profundidad de la FIFO (`4096`) |

El detalle de bits está en [docs/mapa-registros.md](docs/mapa-registros.md) y el comportamiento en [docs/hardware-audio-proc.md](docs/hardware-audio-proc.md).

## Resultados

| Medición | Requisito | Resultado | Evidencia |
|---|---|---|---|
| Arranque desde el encendido | < 10 s | 6,89 s en promedio (6,80–7,00 s) | [Validación](docs/verificacion/sistema.md#tiempo-de-arranque-qa-02-arc-04) |
| Respuesta a botones | < 200 ms | 0,11–13,9 ms (20 mediciones) | [Validación](docs/verificacion/sistema.md#latencia-de-los-controles-ctl-02) |
| Estabilidad | Sin cortes ni reinicios | 12 pistas, 44 min 10 s, 0 vacíos de FIFO dentro de una pista | [Validación](docs/verificacion/sistema.md#reproducción-prolongada-qa-03) |
| Cambio de filtro | < 100 ms | ≤ 2,7 ms: siguiente muestra + FIFO del Audio Core | [Hardware propio](docs/hardware-audio-proc.md#justificación-técnica) |
| Verificación aislada de `audio_proc` | Previa a integrar | 90 verificaciones, 0 fallas; 9 casos bit-exactos | [Verificación](docs/verificacion/audio_proc.md) |
| Pruebas del software | — | 87 verificaciones, 0 fallas | `make -C sw test` |
| Recursos del sistema | — | 4212 ALMs (13 %), 286 M10K (72 %), 6 DSP (7 %); `audio_proc`: 511,8 ALMs, 18 M10K, 6 DSP | [Recursos](docs/recursos-potencia.md) |
| Potencia estimada | — | 718,91 mW (228,03 dinámica, 419,59 estática, 71,29 E/S) | [Potencia](docs/recursos-potencia.md#potencia-estimada) |
| Tiempos | Holguras ≥ 0 | Setup +1,727 ns, hold +0,015 ns | [Recursos](docs/recursos-potencia.md#tiempos) |

### Filtros

Pasa-bajos 1 kHz, pasa-altos 2 kHz y pasa-banda 300–3400 Hz: FIR de 127 taps en hardware propio, elegidos con SW1..SW0. Las dos figuras muestran la respuesta de los coeficientes cuantizados y los espectros de entrada y salida de la simulación del RTL.

![Respuesta de los filtros](docs/img/filtros_respuesta.png)

![Espectros de la verificación](docs/img/verificacion_filtros.png)

### Una muestra en `audio_proc`

![Diagrama de tiempo de una muestra](docs/img/tiempo_muestra.png)

### Demostración en placa (capturas y video)

> Espacio reservado para adjuntar las fotografías del montaje y el enlace al video de la demostración funcional cuando el equipo los comparta:
> - **Montaje completo en la DE1-SoC (OLED, potenciómetro, 7 segmentos y audio):** `docs/img/placa_montaje.jpg` *(por adjuntar)*
> - **Pantalla OLED y displays `HEX5..0` durante la reproducción:** `docs/img/placa_oled_7seg.jpg` *(por adjuntar)*
> - **Video demostrativo (arranque autónomo, controles, filtros y volumen):** *(enlace pendiente de compartir)*

## Entorno de desarrollo

| Requisito | Instalación |
|---|---|
| Ubuntu 24.04 (VM) | — |
| Quartus Prime Lite 25.1std con Nios V y Questa | Instalador de Altera; IP de [fpgacademy/IP_Cores](https://github.com/fpgacademy/IP_Cores) copiados en `<instalación>/ip/` |
| Compilador ARM, Icarus, CMake, FFmpeg, U-Boot tools, Python | `sudo apt install -y gcc-arm-linux-gnueabihf iverilog cmake ffmpeg u-boot-tools python3-numpy python3-scipy python3-matplotlib` |

Antes de usar Quartus se carga el entorno del Taller 9 del curso: `source ~/taller09/scripts/env.sh`. Este script agrega al `PATH` Quartus, Platform Designer, las herramientas del Nios V y Questa, y define la licencia de Questa. Versiones probadas en [docs/herramientas.md](docs/herramientas.md).

Los scripts se ejecutan con `bash` y `python3`; no dependen del bit de ejecución.

## Verificación del módulo `audio_proc`

```bash
bash fpga/sim/audio_proc/run_iverilog.sh          # Icarus Verilog
cd fpga/sim/audio_proc && vsim -c -do run_questa.do   # Questa
```

## Software del HPS

```bash
make -C sw test      # pruebas en PC
make -C sw arm       # binario estático del HPS: sw/build-arm/reproductor
```

## Compilar y programar la FPGA

El programa `control` del Nios V queda dentro del bitstream (`fpga/quartus/ram.hex`), así que se compila antes que la FPGA.

```bash
source ~/taller09/scripts/env.sh
bash fpga/scripts/build_fpga.sh sistema        # genera el sistema de Platform Designer
bash sw/niosv/build.sh control hex             # compila el control del Nios V y genera ram.hex
bash fpga/scripts/build_fpga.sh compilar       # compila el proyecto (o "memoria" si solo cambió ram.hex)
bash fpga/scripts/build_fpga.sh rbf            # reproductor.rbf comprimido, que U-Boot carga desde la SD
bash fpga/scripts/build_fpga.sh programar      # opcional: FPGA por JTAG, hasta apagar la placa
bash fpga/scripts/build_fpga.sh potencia       # opcional: Power Analyzer
python3 tools/reporte_fpga.py fpga/quartus/output_files   # tablas de recursos, tiempos y potencia
```

- **Todo junto:** `bash fpga/scripts/build_fpga.sh todo` ejecuta `sistema`, `control hex`, `compilar`, `rbf` y `programar`.
- **Depurar el Nios V sin recompilar la FPGA:** `bash sw/niosv/build.sh control descargar`.

## Compilar el artículo IEEE

Requiere TeX Live con `latexmk`, `IEEEtran` y `babel` (`spanish`):

```bash
make -C docs/paper pdf    # genera docs/paper/paper_reproductor_audio.pdf
```

## Preparar la microSD

Imagen: Linux Console de Terasic para la DE1-SoC (`DE1_SoC_SD.img`, kernel 3.12). `/dev/sdX` es la microSD: `lsblk -o NAME,SIZE,RM,FSTYPE` la muestra con `RM` = 1. `dd` borra todo su contenido.

```bash
unzip -p DE1_SoC_SD.zip DE1_SoC_SD.img | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
make -C sw arm                                                  # binario del HPS
bash tools/preparar_canciones.sh canciones.zip sd_final         # WAV a 44,1, 16 y 8 kHz con metadatos
sudo bash tools/preparar_sd.sh /dev/sdX sd_final                # FPGA, reproductor, arranque y canciones
```

`preparar_sd.sh` hace tres cosas:
- Copia `reproductor.rbf` y `u-boot.scr` a la partición FAT. Con ellos, U-Boot configura la FPGA, arranca sin espera y el kernel arranca sin mensajes.
- Instala el reproductor en `/home/root` y el servicio `/etc/init.d/reproductor`.
- Mueve a `/etc/rc-desactivados` los servicios de red, SSH, web y demostración que retrasan el arranque.

Para canciones sintéticas de prueba: `python3 tools/gen_test_wavs.py sd_prueba`.

## Uso del sistema

1. Con la microSD preparada, colocar SW10 en MSEL = `01010` (interruptores 1 ON, 2 OFF, 3 ON, 4 OFF, 5 ON).
2. Encender la placa. U-Boot configura la FPGA, la pantalla muestra "Iniciando el HPS..." y luego la pista 1.

| Control | Función |
|---|---|
| KEY3 / KEY2 / KEY1 / KEY0 | Anterior / stop / reproducir-pausa / siguiente |
| SW1..SW0 | `00` bypass, `01` pasa-bajos, `10` pasa-altos, `11` pasa-banda |
| Potenciómetro | Volumen |
| OLED | Estado, pista `NN/NN`, título, artista, álbum, tiempo / duración, frecuencia, barra de progreso, volumen y filtro |
| HEX3..HEX0 / HEX5..HEX4 | Tiempo MM:SS / número de pista |

| Conexión | Header | Pines |
|---|---|---|
| Potenciómetro | ADC (2x5) | 1 VCC5, 2 ADC_IN0 (cursor), 10 GND |
| Pantalla OLED | GPIO 0 (2x20) | 1 SDA, 2 SCL, 29 3,3 V, 30 GND |
| Parlante | LINE OUT | Amplificador externo |
| Consola del HPS | UART to USB (Mini-B) | 115 200 baudios, usuario `root` |
| Consola del Nios V | USB-Blaster (tipo B) | `juart-terminal` |

**Consolas:**
- **HPS:** muestra el tiempo de arranque, cada cambio de estado y una línea `[audio]` por pista con los contadores de la FIFO.
- **Nios V:** muestra la latencia de cada botón.
- **Servicio:** `/etc/init.d/reproductor stop|start` detiene o lanza el reproductor.

Para cargar otro `.sof` por JTAG, primero se detiene el reproductor, porque programar la FPGA reinicia el buzón y el puente:

```bash
/etc/init.d/reproductor stop                                  # placa: deja de usar el puente
bash fpga/scripts/build_fpga.sh programar                     # PC: FPGA por JTAG
/etc/init.d/reproductor start                                 # placa: puente LW y reproductor
```

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `fpga/ip/audio_proc/` | RTL del módulo personalizado y su componente de Platform Designer (`audio_proc_hw.tcl`) |
| `fpga/sim/audio_proc/` | Testbench autoverificable, vectores y scripts de simulación |
| `fpga/scripts/` | Generación del sistema de Platform Designer por Tcl, compilación, `.rbf` y potencia |
| `fpga/quartus/` | Proyecto de Quartus: top-level, pines y restricciones de tiempo |
| `sw/src`, `sw/tests` | Software del HPS en C y pruebas unitarias |
| `sw/niosv/` | Aplicaciones bare metal del Nios V/m (`control`: botones, volumen y pantalla OLED; `bringup`: prueba de la etapa 1) |
| `sd/` | Archivos de arranque que se instalan en la microSD |
| `tools/` | Diseño de filtros, modelo de referencia, diagramas de tiempo, resumen de reportes, conversión ELF a HEX, canciones y microSD |
| `docs/` | Documentación de diseño, evidencias de verificación y artículo técnico IEEE en `docs/paper/` |
