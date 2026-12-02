# Co-diseño Hardware/Software de SoC con Hardware Personalizado para Reproductor de Audio Avanzado

Proyecto II de CE-1113 Sistemas Empotrados, Instituto Tecnológico de Costa Rica. Reproductor de audio sobre la DE1-SoC:
- **HPS:** un ARM Cortex-A9 con Linux mínimo lee canciones WAV de la microSD y envía las muestras a un módulo de hardware propio en la FPGA (`audio_proc`).
- **`audio_proc`:** aplica filtros FIR y volumen, lleva el tiempo de reproducción en los displays de 7 segmentos y escribe en el Audio Core del codec WM8731.
- **Nios V/m:** en bare metal, atiende los botones por interrupción, el volumen y una pantalla OLED por I2C.
- **Arranque:** la placa arranca sola desde la microSD en unos 7 s.

**Equipo:** Gabriel Bolaños Barboza, Yerik Chaves Serrano, Emmanuel Esquivel Chavarría y Sergio Marín Zuñiga · **Flujo de trabajo:** [docs/CONTRIBUTING.md](docs/CONTRIBUTING.md) · **Planificación:** [Issues](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/issues) · [Projects](https://github.com/Yerik1/Reproductor-de-Audio-Avanzado/projects) · **Paper técnico:** [Artículo IEEE (PDF)](docs/paper/paper_reproductor_audio.pdf)

## Contenido

- [Demostración en placa](#demostración-en-placa)
- [Inicio rápido](#inicio-rápido)
- [Materiales](#materiales)
- [Entorno de desarrollo e instalación](#entorno-de-desarrollo-e-instalación)
- [Verificación del módulo `audio_proc`](#verificación-del-módulo-audio_proc)
- [Software del HPS](#software-del-hps)
- [Compilar y programar la FPGA](#compilar-y-programar-la-fpga)
- [Compilar el artículo IEEE](#compilar-el-artículo-ieee)
- [Preparar la microSD](#preparar-la-microsd)
- [Uso del sistema](#uso-del-sistema)
- [Arquitectura](#arquitectura)
- [Resultados](#resultados)
- [Documentación](#documentación)
- [Estructura del repositorio](#estructura-del-repositorio)

## Demostración en placa

**Video demostrativo** (arranque autónomo desde la microSD, controles por botones, cambio de filtros con SW1..SW0 y volumen con el potenciómetro): 



https://github.com/user-attachments/assets/c68a2828-2f2d-473b-80ec-fa19c1e70328



<video src="docs/img/Demo.mp4" controls width="640">
  Tu visor no reproduce video incrustado: <a href="docs/img/Demo.mp4">abrir Demo.mp4</a>.
</video>

<table>
  <tr>
    <td align="center" width="33%"><img src="docs/img/placa_sistema_completo.jpg" width="260" alt="Sistema completo en la DE1-SoC"></td>
    <td align="center" width="33%"><img src="docs/img/placa_oled.jpg" width="260" alt="Pantalla OLED con metadatos"></td>
    <td align="center" width="33%"><img src="docs/img/placa_7seg_tiempo.jpg" width="260" alt="Pista y tiempo en los displays de 7 segmentos"></td>
  </tr>
  <tr>
    <td><b>Sistema completo:</b> DE1-SoC con la OLED en GPIO 0, el potenciómetro en el header ADC y el amplificador con parlante en LINE OUT. HEX5..4 muestran la pista (06) y HEX3..0 el tiempo transcurrido.</td>
    <td><b>Pantalla OLED SSD1306 (I2C, Nios V):</b> estado de reproducción y pista en la franja superior, y debajo título, artista y álbum leídos de los metadatos del WAV.</td>
    <td><b>Tiempo en 7 segmentos:</b> pista 05 en HEX5..4 y <code>02:35</code> en HEX3..0, que genera <code>audio_proc</code> (registro <code>TIME</code>) a partir de las muestras entregadas al Audio Core y que coincide con el tiempo de la OLED.</td>
  </tr>
</table>

## Inicio rápido

Para quien ya tiene las herramientas instaladas ([Entorno de desarrollo](#entorno-de-desarrollo-e-instalación)):

```bash
git clone https://github.com/Yerik1/Reproductor-de-Audio-Avanzado.git
cd Reproductor-de-Audio-Avanzado
make -C sw test                                # pruebas del software en PC: RESULTADO: PASS
bash fpga/sim/audio_proc/run_iverilog.sh       # verificación aislada de audio_proc: RESULTADO: PASS
source tools/env.example.sh                    # Quartus, Platform Designer, Nios V y Questa en el PATH
bash fpga/scripts/build_fpga.sh todo           # sistema, control del Nios V, compilación, .rbf y programación JTAG
```

Para que la placa arranque sola: [Preparar la microSD](#preparar-la-microsd) y [Uso del sistema](#uso-del-sistema).

## Materiales

| Componente | Cant. | Uso | Conexión |
|---|---|---|---|
| Tarjeta Terasic DE1-SoC (Cyclone V `5CSEMA5F31C6`) y su fuente de 12 V | 1 | Plataforma del SoC | — |
| microSD con la imagen Linux Console de Terasic | 1 | Arranque, bitstream y canciones | Ranura microSD |
| Pantalla OLED SSD1306 128×64, I2C (GND, VCC, SCL, SDA) | 1 | Metadatos, estado, filtro y volumen | GPIO 0: 1 SDA, 2 SCL, 29 3,3 V, 30 GND |
| Potenciómetro lineal de 5 kΩ (B5K) | 1 | Volumen | Header ADC: 1 VCC5, 2 ADC_IN0, 10 GND |
| Módulo amplificador PAM y parlante | 1 | Salida de audio | LINE OUT (jack verde) |
| Cable USB Mini-B | 1 | Consola serie del HPS | UART to USB |
| Cable USB tipo B | 1 | USB-Blaster: JTAG y consola del Nios V | USB-Blaster |
| Placa perforada y cables dupont | — | Montaje de la OLED y el potenciómetro | — |

## Entorno de desarrollo e instalación

| Requisito | Instalación |
|---|---|
| Ubuntu 24.04 (VM) | — |
| Quartus Prime Lite 25.1std con Nios V y Questa | Instalador de Altera; IP de [fpgacademy/IP_Cores](https://github.com/fpgacademy/IP_Cores) copiados en `<instalación>/ip/` |
| Compilador ARM, Icarus, CMake, FFmpeg, U-Boot tools, Python | `sudo apt install -y gcc-arm-linux-gnueabihf iverilog cmake ffmpeg u-boot-tools python3-numpy python3-scipy python3-matplotlib` |

1. Clonar el repositorio: `git clone https://github.com/Yerik1/Reproductor-de-Audio-Avanzado.git`.
2. Instalar Quartus Prime Lite 25.1std desde el sitio de descargas de Altera, marcando soporte para Cyclone V, Nios V (con RiscFree) y Questa Altera Starter FPGA Edition. La licencia gratuita de Questa se pide en el Intel Self-Service Licensing Center.
3. Copiar los IP de [fpgacademy/IP_Cores](https://github.com/fpgacademy/IP_Cores) (Audio Core, configuración del códec y ADC) en `<instalación>/ip/`.
4. Instalar las herramientas de Ubuntu con el comando `apt` de la tabla.
5. Cargar el entorno antes de usar Quartus, en cada terminal:
   ```bash
   export QUARTUS_HOME=$HOME/altera_lite/25.1std   # solo si instaló en otra ruta
   source tools/env.example.sh                     # equivale a source ~/taller09/scripts/env.sh
   ```
   La plantilla [`tools/env.example.sh`](tools/env.example.sh) agrega al `PATH` Quartus, Platform Designer, las herramientas del Nios V, el compilador RISC-V y Questa, define `LM_LICENSE_FILE` y avisa si falta alguna herramienta.
6. Comprobar la instalación: `quartus_sh --version`, `vsim -version` y `make -C sw test`.

Quien tenga el entorno del Taller 9 del curso puede usar `source ~/taller09/scripts/env.sh` en lugar de la plantilla. Versiones probadas en [docs/herramientas.md](docs/herramientas.md).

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
source tools/env.example.sh      # o ~/taller09/scripts/env.sh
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

Imagen: Linux Console de Terasic para la DE1-SoC (`DE1_SoC_SD.img`, kernel 3.12), disponible en la pestaña *Resources* (System CD / Linux BSP) de la [página de la DE1-SoC de Terasic](https://www.terasic.com.tw/cgi-bin/page/archive.pl?Language=English&CategoryNo=167&No=836&PartNo=4). `/dev/sdX` es la microSD: `lsblk -o NAME,SIZE,RM,FSTYPE` la muestra con `RM` = 1. `dd` borra todo su contenido.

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

**Problemas frecuentes** (la placa no pasa de U-Boot, la OLED se queda en "Iniciando el HPS...", sin audio): ver [Contingencias](docs/demo.md#contingencias).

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

### Flujo de datos y de control

Secuencia en tiempo de ejecución entre la tarjeta microSD, el hardware personalizado `audio_proc`, el procesador Nios V/m y la pantalla OLED:

**Una muestra de audio, de la microSD al parlante:**

```mermaid
sequenceDiagram
    autonumber
    participant SD as microSD
    participant HPS as HPS reproductor
    participant AP as audio_proc
    participant AC as Audio Core
    participant HEX as HEX5..0
    SD->>HPS: bloque PCM del WAV
    HPS->>HPS: rs_process convierte a 48 kHz
    HPS->>AP: lee FIFO_SPACE por el puente LW
    loop mientras haya espacio en la FIFO
        HPS->>AP: escribe DATA con L en 31..16 y R en 15..0
    end
    AP->>AP: FIFO, FIR de 127 taps elegido por SW1..0 y VOLUME Q1.15
    AP->>AC: lee FIFOSPACE por el maestro m0 con waitrequest
    AP->>AC: escribe LEFTDATA y RIGHTDATA
    AC-->>AP: par aceptado
    AP->>AP: PLAYED más 1 y TIME en BCD MMSS
    AP->>HEX: tiempo MM:SS y número de pista
```

**Un botón, del Nios V al HPS y de vuelta a la pantalla (buzón sin bloqueos):**

```mermaid
sequenceDiagram
    autonumber
    participant KEY as KEY3..0
    participant NV as Nios V control
    participant MBX as Buzón 4 KB
    participant HPS as HPS reproductor
    participant OLED as OLED SSD1306
    KEY->>NV: IRQ 2 por flanco
    NV->>NV: la ISR limpia edge capture y guarda mtime
    NV->>MBX: mbx_push_cmd escribe el comando y avanza cmd_head
    HPS->>MBX: mbx_pop_cmd lee el comando y avanza cmd_tail
    HPS->>HPS: player_command actualiza la máquina de estados
    NV->>NV: ve avanzar cmd_tail e imprime la latencia
    HPS->>MBX: mbx_publish con seq impar, escribe el estado y deja seq par
    NV->>MBX: mbx_read_status acepta solo seq par y sin cambios
    NV->>OLED: ui_render y oled_page por I2C
```

Cada procesador escribe solo sus propios campos del buzón (`cmd_head` el Nios V; `cmd_tail`, `seq` y el estado el HPS), así que no se necesitan bloqueos. Detalle en [docs/diseno-software.md](docs/diseno-software.md#buzón-hps--nios-v).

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

### API principal del software

| Función / tipo | Procesador | Qué hace |
|---|---|---|
| `player_init(p, cat, out)` / `player_command(p, cmd)` | HPS | Inicia la máquina de estados (Detenido, pista 1) y aplica `PLAY_PAUSE`, `STOP`, `NEXT` o `PREV` |
| `player_poll(p)` | HPS | Llena la FIFO de `audio_proc` según `FIFO_SPACE` y pasa a la pista siguiente al terminar la actual |
| `audio_out_t` | HPS | Interfaz que usa `player` para hablar con `audio_proc` (espacio, FIFO vacía, escribir, `CTRL`, `TRACK`): en la placa son punteros a `/dev/mem` y en las pruebas un modelo simulado |
| `catalog_load(c, dir)` / `wav_parse(f, info)` | HPS | Lista ordenada de WAV válidos; valida PCM de 16 bits y extrae `INAM`, `IART`, `IPRD` |
| `rs_process(r, in, …, out, max)` | HPS | Interpolación lineal Q32.32 de 8/16/44,1 kHz a 48 kHz, empaquetada en el formato de `DATA` |
| `mbx_push_cmd` / `mbx_pop_cmd`, `mbx_publish` / `mbx_read_status` | Nios V / HPS | Cola de comandos y estado con secuencia par/impar en el buzón compartido |
| `ui_render(fb, v)` / `oled_page(page, data)` | Nios V | Dibuja la vista en un framebuffer de 8×128 y la envía por I2C a la SSD1306 |

API completa con firmas y valores de retorno: [docs/diseno-software.md](docs/diseno-software.md#api-de-los-módulos).

## Resultados

| Medición | Requisito | Resultado | Tipo | Evidencia |
|---|---|---|---|---|
| Arranque desde el encendido | < 10 s | 6,89 s en promedio (6,80–7,00 s) | Medido en placa (cronómetro y consola serie) | [Validación](docs/verificacion/sistema.md#tiempo-de-arranque-qa-02-arc-04) |
| Respuesta a botones | < 200 ms | 0,11–13,9 ms (20 mediciones) | Medido en placa (`mtime` del Nios V) | [Validación](docs/verificacion/sistema.md#latencia-de-los-controles-ctl-02) |
| Cambio de canción | < 2 s | Comando aplicado en ≤ 13,9 ms; 0,2 ms de silencio entre pistas | Medido en placa (comando) y prueba de `player` (silencio) | [Requisitos R-04](docs/requisitos.md#funcionalidades-del-reproductor) |
| Estabilidad | Sin cortes ni reinicios | 12 pistas, 44 min 10 s, 0 vacíos de FIFO dentro de una pista | Medido en placa | [Validación](docs/verificacion/sistema.md#reproducción-prolongada-qa-03) |
| Cambio de filtro | < 100 ms | ≤ 2,7 ms: siguiente muestra (21 µs) + FIFO del Audio Core (128 muestras) | Cálculo analítico, no medido en placa | [Hardware propio](docs/hardware-audio-proc.md#justificación-técnica) |
| Verificación aislada de `audio_proc` | Previa a integrar | 90 verificaciones, 0 fallas; 9 casos bit-exactos | Simulación RTL (Icarus y Questa) | [Verificación](docs/verificacion/audio_proc.md) |
| Pruebas del software | — | 87 verificaciones, 0 fallas | Pruebas en PC | `make -C sw test` → `RESULTADO: PASS` |
| Recursos del sistema | — | 4212 ALMs (13 %), 286 M10K (72 %), 6 DSP (7 %); `audio_proc`: 511,8 ALMs, 18 M10K, 6 DSP | Reporte del Fitter | [Recursos](docs/recursos-potencia.md) |
| Potencia estimada | — | 718,91 mW (228,03 dinámica, 419,59 estática, 71,29 E/S) | Estimación sin vectores (12,5 % de conmutación) | [Potencia](docs/recursos-potencia.md#potencia-estimada) |
| Tiempos | Holguras ≥ 0 | Setup +1,727 ns, hold +0,015 ns | Timing Analyzer | [Recursos](docs/recursos-potencia.md#tiempos) |

> [!NOTE]
> **Medido en placa** son corridas reales en la DE1-SoC sin PC (registros en `docs/verificacion/*.log`). El **cambio de filtro** es un cálculo a partir del diseño: el filtro se elige al sacar cada muestra de la FIFO, así que el peor caso es la FIFO de 128 muestras del Audio Core a 48 kHz. La **potencia** es una estimación de Power Analyzer sin VCD (conmutación por defecto del 12,5 %, confianza *Low*): sirve para comparar bloques y no es una medición.

### Filtros

Pasa-bajos 1 kHz, pasa-altos 2 kHz y pasa-banda 300–3400 Hz: FIR de 127 taps en hardware propio, elegidos con SW1..SW0. Las dos figuras muestran la respuesta de los coeficientes cuantizados y los espectros de entrada y salida de la simulación del RTL.

![Respuesta de los filtros](docs/img/filtros_respuesta.png)

![Espectros de la verificación](docs/img/verificacion_filtros.png)

### Una muestra en `audio_proc`

Diagrama de la simulación del RTL (pasa-bajos, ciclos de 20 ns, eje cortado entre los ciclos 11 y 132): en el ciclo 2 `pop` saca la muestra de la FIFO, en el 3 entra en `LOAD`, del 4 al 132 el `MAC` recorre las 128 posiciones del FIR, del 132 al 137 pasa por `DRAIN`, `SCALE`, `VOL` y `OUT`, y en el 139 el resultado queda en `out_valid`. En el ciclo 140 lo toma el escritor hacia el Audio Core (`w_busy`) mientras sale de la FIFO la muestra siguiente, así que el cálculo de una muestra se solapa con la escritura de la anterior. Una muestra ocupa 138 ciclos, el **13,3 %** de los 1041 disponibles por muestra a 48 kHz con reloj de 50 MHz. Detalle en [docs/hardware-audio-proc.md](docs/hardware-audio-proc.md#diagramas-de-tiempo).

![Diagrama de tiempo de una muestra](docs/img/tiempo_muestra.png)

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
| `tools/env.example.sh` | Plantilla del entorno de Quartus, Nios V y Questa |
| `docs/` | Documentación de diseño, evidencias de verificación y artículo técnico IEEE en `docs/paper/` |
