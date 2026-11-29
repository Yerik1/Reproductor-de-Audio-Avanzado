# Co-diseño Hardware/Software de SoC con Hardware Personalizado para Reproductor de Audio Avanzado

Proyecto II de CE-1113 Sistemas Empotrados, Instituto Tecnológico de Costa Rica. Reproductor de audio sobre la DE1-SoC: el HPS (ARM Cortex-A9 con Linux mínimo) lee canciones WAV de la microSD y envía las muestras a un módulo de hardware propio en la FPGA (`audio_proc`), que aplica filtros FIR y volumen, lleva el tiempo de reproducción en los displays de 7 segmentos y escribe en el Audio Core del codec WM8731. Un Nios V/m en bare metal atiende los botones por interrupción, el volumen y una pantalla OLED por I2C. La placa arranca sola desde la microSD.

**Equipo:** Yerik, Emmanuel, Gabriel y Sergio · **Flujo de trabajo:** [CONTRIBUTING.md](CONTRIBUTING.md) · **Planificación:** [BACKLOG.md](BACKLOG.md)

## Arquitectura

Partición hardware/software y justificación: [docs/arquitectura.md](docs/arquitectura.md). Registros y secuencias de uso: [docs/mapa-registros.md](docs/mapa-registros.md). Software, máquina de estados y buzón: [docs/diseno-software.md](docs/diseno-software.md).

```mermaid
flowchart LR
    SD[("microSD")] --> HPS["HPS: player"]
    HPS -- "muestras" --> AP["audio_proc<br/>FIFO · FIR · volumen · tiempo"]
    AP -- "Avalon-MM" --> AC["Audio Core"] --> OUT(("LINE OUT"))
    SW[["SW1..0"]] --> AP --> HEX[["HEX5..0"]]
    KEY[["KEY3..0"]] -- "IRQ" --> NV["Nios V/m"]
    POT[["Potenciómetro"]] --> ADC["ADC"] --> NV
    NV -- "volumen" --> AP
    NV -- "I2C" --> OLED[["OLED SSD1306"]]
    HPS <-- "buzón" --> NV
```

## Estructura del repositorio

| Ruta | Contenido |
|---|---|
| `fpga/ip/audio_proc/` | RTL del módulo personalizado y su componente de Platform Designer (`audio_proc_hw.tcl`) |
| `fpga/sim/audio_proc/` | Testbench autoverificable, vectores y scripts de simulación |
| `fpga/scripts/` | Generación del sistema de Platform Designer por Tcl y compilación |
| `fpga/quartus/` | Proyecto de Quartus: top-level, pines y restricciones de tiempo |
| `sw/src`, `sw/tests` | Software del HPS en C y pruebas unitarias |
| `sw/niosv/` | Aplicaciones bare metal del Nios V/m (`control`: botones, volumen y pantalla OLED) |
| `sd/` | Archivos de arranque que se instalan en la microSD (servicio, script de inicio y script de U-Boot) |
| `tools/` | Diseño de filtros, modelo de referencia, conversión ELF a HEX y preparación de canciones y de la microSD |
| `docs/` | Diseño, mapa de registros, evidencias de verificación |

## Verificación del módulo `audio_proc`

```bash
cd fpga/sim/audio_proc && ./run_iverilog.sh
```

Resultados y casos: [docs/verificacion/audio_proc.md](docs/verificacion/audio_proc.md).

![Respuesta de los filtros](docs/img/filtros_respuesta.png)

## Software del HPS

```bash
cd sw && make test      # pruebas en PC
cd sw && make arm       # binario estático del HPS: sw/build-arm/reproductor
```

Canciones para la SD (WAV PCM 16 bits con metadatos LIST/INFO):

```bash
python3 tools/gen_test_wavs.py sd_prueba            # 12 pistas sintéticas a 8, 16 y 44,1 kHz
tools/prepare_music.sh musica/ sd_final 44100       # conversión de canciones propias con ffmpeg
```

## Compilar y programar la FPGA

Requiere Quartus Prime Lite 25.1std y los IP de [fpgacademy/IP_Cores](https://github.com/fpgacademy/IP_Cores) copiados en `<instalación>/ip/`. El programa `control` del Nios V queda dentro del bitstream (`fpga/quartus/ram.hex`), así que se compila antes que la FPGA.

```bash
source ~/taller09/scripts/env.sh          # PATH de Quartus, Questa y Nios V
fpga/scripts/build_fpga.sh sistema        # genera el sistema de Platform Designer
sw/niosv/build.sh control hex             # compila el control del Nios V y genera ram.hex
fpga/scripts/build_fpga.sh compilar       # compila el proyecto (o "memoria" si solo cambió ram.hex)
fpga/scripts/build_fpga.sh programar      # FPGA por JTAG, hasta apagar la placa
fpga/scripts/build_fpga.sh rbf            # reproductor.rbf comprimido, que U-Boot carga desde la SD
```

`fpga/scripts/build_fpga.sh todo` ejecuta `sistema`, `control hex`, `compilar`, `rbf` y `programar`. Para depurar el Nios V sin recompilar la FPGA: `sw/niosv/build.sh control descargar`.

## Preparar la microSD

Imagen: Linux Console de Terasic para la DE1-SoC (`DE1_SoC_SD.img`, kernel 3.12). Requiere `ffmpeg` y `u-boot-tools`.

```bash
unzip -p DE1_SoC_SD.zip DE1_SoC_SD.img | sudo dd of=/dev/sdX bs=4M conv=fsync status=progress
make -C sw arm                                             # binario del HPS
tools/preparar_canciones.sh canciones.zip sd_final         # WAV a 44,1, 16 y 8 kHz con metadatos
sudo tools/preparar_sd.sh /dev/sdX sd_final                # FPGA, reproductor, arranque y canciones
```

`preparar_sd.sh` copia `reproductor.rbf` y `u-boot.scr` a la partición FAT (U-Boot configura la FPGA, arranca sin espera y con el kernel sin mensajes), instala el reproductor en `/home/root` y el servicio `/etc/init.d/reproductor`, y mueve a `/etc/rc-desactivados` los servicios de red, SSH, web y demostración que retrasan el arranque.

## Ejecutar en la placa

Con la microSD preparada y SW10 en MSEL = `01010` (interruptores 1 ON, 2 OFF, 3 ON, 4 OFF, 5 ON), basta encender la placa: U-Boot configura la FPGA, la pantalla muestra "Iniciando el HPS..." y en pocos segundos la pista 1. La consola serie (puerto UART to USB, 115200 baudios, usuario `root`) muestra el tiempo de arranque; `/etc/init.d/reproductor stop|start` detiene o lanza el reproductor.

Para cargar otro `.sof` por JTAG, primero se detiene el reproductor (programar la FPGA reinicia el buzón y el puente):

```bash
/etc/init.d/reproductor stop                             # placa: deja de usar el puente
fpga/scripts/build_fpga.sh programar                     # PC: FPGA por JTAG
/etc/init.d/reproductor start                            # placa: puente LW y reproductor
```

Botones: KEY3 anterior, KEY2 stop, KEY1 reproducir/pausa, KEY0 siguiente. SW1..SW0 seleccionan el filtro y el potenciómetro en ADC_IN0 controla el volumen.

| Conexión | Header | Pines |
|---|---|---|
| Potenciómetro | ADC (2x5) | 1 VCC5, 2 ADC_IN0 (cursor), 10 GND |
| Pantalla OLED | GPIO 0 (2x20) | 1 SDA, 2 SCL, 29 3,3 V, 30 GND |
