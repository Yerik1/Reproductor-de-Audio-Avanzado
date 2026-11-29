# Mapa de memoria y contrato HW/SW

**Issue:** ARC-03, UI-02 · **Estado:** registros de `audio_proc` verificados en simulación y en la placa desde el HPS y el Nios V; mapa generado por [`fpga/scripts/build_system.tcl`](../fpga/scripts/build_system.tcl).

## Arquitectura interna de `audio_proc`

```mermaid
flowchart LR
    AVS["Esclavo Avalon-MM s0<br/>(32 bits, latencia rd = 1)"] --> REGS["Banco de registros<br/>CTRL · VOLUME · TRACK<br/>COEF_ADDR/DATA · STATUS"]
    AVS -- "DATA [31:0]" --> FIFO["audio_proc_fifo<br/>4096 x 32 bits (M10K)"]
    SW["SW1..0"] --> SYNC["Sincronizador<br/>2 flip-flops"] --> FIR
    REGS --> FIR["audio_proc_fir<br/>Historial L/R (128x16)<br/>4 bancos coef (512x16)<br/>2x MAC 40b + Vol Q1.15"]
    FIFO -- "pop (cuando RUN=1)" --> FIR
    FIR -- "out_l, out_r" --> WR["FSM Maestra Avalon-MM m0<br/>W_IDLE/RD/BACKOFF/WL/WR"]
    WR -- "0x4 FIFOSPACE / 0x8 L / 0xC R" --> AC["Audio Core"]
    WR -- "sample_done" --> CNT["Contador PLAYED<br/>Divisor FS_HZ=48000<br/>BCD MM:SS + Estadísticas"]
    CNT --> HEX["Decodificadores 7 seg<br/>HEX3..0 (MM:SS) · HEX5..4 (TRACK)"]
    REGS --> HEX
```

### Justificación aritmética del *datapath* (Q1.15 y acumulador de 40 bits)

- **Representación de señal y coeficientes:** Las muestras PCM de entrada y los coeficientes FIR $h[k]$ se representan en complemento a dos Q1.15 ($[-1, 1 - 2^{-15}]$), salvo cuando la respuesta requiere ligera ganancia (los filtros diseñados con ventana Hamming cumplen $\sum_{k=0}^{126} |h[k]| < 2,1$).
- **Dimensionamiento del acumulador sin desbordamiento:** Cada producto `hl_q * c_q` ocupa 32 bits con signo (formato Q2.30, rango hasta $2^{30}$). Al sumar hasta $N_T = 128$ términos, la suma máxima teórica es $128 \times 2^{30} = 2^{37}$, que cabe con margen completo en el acumulador `acc_l/acc_r` de **40 bits con signo** (8 bits de guarda sobre Q2.30, rango $\pm 2^{39}-1$).
- **Redondeo simétrico y saturación:** Antes de truncar los 15 bits fraccionarios (`>>> 15`), se suma $2^{14} = 16384$ (`acc + 40'sd16384`) para redondear al entero más cercano sin sesgo DC. Luego `sat16()` recorta el resultado al intervalo $[-32768, 32767]$. En la etapa de volumen `S_VOL`, la ganancia sin signo `volume` (donde `0x8000` representa $1,0$) multiplica la salida filtrada y vuelve a redondear (`+ 33'sd16384 >>> 15`) y saturar.

### Temporización de interfaces y *pipeline*

1. **Esclavo Avalon-MM (`s0` a `50 MHz`):** Las escrituras (`avs_write`) se registran en el flanco de subida del reloj sin ciclos de espera (`waitrequest` implícito en 0). Las lecturas (`avs_read`) responden en el ciclo siguiente (**latencia fija de lectura = 1 ciclo**).
2. **Latencia del motor FIR (`audio_proc_fir`):**
   - **Modo *bypass* (`sel = 0`):** `S_IDLE` $\to$ `S_VOL` $\to$ `S_OUT` $\to$ `S_IDLE` (**3 ciclos** en `u_fir`, ~5 ciclos totales con `eng`).
   - **Modo FIR activo (`sel = 1..3`):** `E_LOAD` (1 ciclo) + `S_MAC` (`128` ciclos leyendo historial/coeficientes con pipeline `v1` y `v2`) + `S_DRAIN` (2 ciclos para vaciar `v1/v2`) + `S_SCALE` (1) + `S_VOL` (1) + `S_OUT` (1) = **~135 ciclos por muestra estéreo** (`2,70 µs` a `50 MHz`), consumiendo apenas el `13,0 %` del presupuesto de `1041` ciclos disponibles entre muestras a `48 kHz` (`20,83 µs`).
   - El cambio de filtro por `SW1..0` o registro `CTRL` surte efecto en la **siguiente muestra** que sale de la FIFO (`20,83 µs` << `100 ms`).
3. **Maestro Avalon-MM (`m0` hacia Audio Core):** Opera con *handshaking* completo de `avm_waitrequest`. Al iniciar (`credits == 0`), lee `AC_FIFOSPACE` (`0x4`) en `W_RD`; toma $\min(\text{WSLC}, \text{WSRC})$ como créditos disponibles. Si ambos son 0, espera `256` ciclos en `W_BACKOFF` antes de reconsultar. Con crédito $\ge 1$, escribe `LEFTDATA` (`0x8`) en `W_WL` manteniendo dirección, dato y `avm_write=1` estables hasta que `avm_waitrequest == 0`, e inmediatamente pasa a `W_WR` para escribir `RIGHTDATA` (`0xC`), garantizando pares L/R atómicos incluso ante un `FLUSH`.

## Mapa de memoria

Las direcciones son las mismas para el Nios V y para el HPS: el puente LW del HPS empieza en `0xFF200000`, así que el HPS ve `audio_proc_0` en el offset `0x00000` y `mailbox` en `0x10000` de su ventana. Se conservan las direcciones del DE1-SoC Computer de FPGAcademy para los periféricos de University Program.

| Componente | Dirección | Tamaño | Maestros | IRQ Nios V | Función |
|---|---|---|---|---|---|
| `ram` | `0x00000000` | 256 KB | Nios V | — | Programa y datos del Nios V; se inicializa con `fpga/quartus/ram.hex` en el bitstream |
| `cpu.dm_agent` | `0x0A000000` | — | Nios V | — | Módulo de depuración |
| `audio_proc_0` | `0xFF200000` | 64 B | Nios V, HPS | — | Muestras, filtros, volumen, tiempo y 7 segmentos |
| `key_pio` | `0xFF200050` | 16 B | Nios V | 2 | KEY3..KEY0, flanco de subida de `~KEY` (al presionar) |
| `jtag_uart` | `0xFF201000` | 8 B | Nios V | 8 | Consola de depuración |
| `cpu.timer_sw_agent` | `0xFF202100` | 16 B | Nios V | — | `mtime`, `mtimecmp`, `msip` |
| `av_config` | `0xFF203000` | 16 B | Nios V | — | Configuración I2C del WM8731 (48 kHz, 32 bits) |
| `audio` | `0xFF203040` | 16 B | Nios V, `audio_proc_0.m0` | — | Audio Core: `CONTROL`, `FIFOSPACE`, `LEFTDATA`, `RIGHTDATA` |
| `adc` | `0xFF204000` | 32 B | Nios V | — | ADC de 8 canales; potenciómetro en CH0 |
| `mailbox` | `0xFF210000` | 4 KB | Nios V, HPS | — | Buzón: comandos y estado del reproductor ([`sw/src/mailbox.h`](../sw/src/mailbox.h)) |
| `oled_pio` | `0xFF200060` | 16 B | Nios V | — | I2C de la pantalla OLED en colector abierto: bit 0 SDA (`GPIO_0[0]`), bit 1 SCL (`GPIO_0[1]`) |

## Registros de `audio_proc`

Accesos de 32 bits. Encabezado C: [`sw/src/audio_proc_regs.h`](../sw/src/audio_proc_regs.h).

| Offset | Nombre | Acceso | Reset | Descripción |
|---|---|---|---|---|
| `0x00` | `ID` | RO | `0x41554450` | Identificador "AUDP"; primera prueba del puente |
| `0x04` | `CTRL` | RW | `0x100` | Control (ver campos) |
| `0x08` | `STATUS` | RO | — | Estado (ver campos) |
| `0x0C` | `FIFO_SPACE` | RO | `FIFO_DEPTH` | Muestras estéreo que se pueden escribir sin pérdida |
| `0x10` | `DATA` | WO | — | `[31:16]` izquierda, `[15:0]` derecha, PCM 16 bits con signo a 48 kHz |
| `0x14` | `VOLUME` | RW | `0x8000` | Ganancia Q1.15 sin signo; `0x8000` = 1,0 |
| `0x18` | `PLAYED` | RO | 0 | Muestras estéreo escritas en el Audio Core desde `TIME_CLR` |
| `0x1C` | `TIME` | RO | 0 | Tiempo en BCD: `[15:12]` decenas de minuto … `[3:0]` unidades de segundo |
| `0x20` | `TRACK` | RW | 0 | Pista mostrada en HEX5..HEX4 (0 apaga ambos) |
| `0x24` | `UNDERRUN` | RO | 0 | Veces que la FIFO quedó vacía con `RUN = 1` |
| `0x28` | `COEF_ADDR` | RW | 0 | `{banco[1:0], tap[6:0]}` |
| `0x2C` | `COEF_DATA` | WO | — | Escribe el coeficiente Q1.15 en `COEF_ADDR` y lo incrementa |
| `0x30` | `OVERFLOW` | RO | 0 | Escrituras a `DATA` descartadas por FIFO llena |
| `0x34` | `FIFO_DEPTH` | RO | 4096 | Capacidad de la FIFO |

### Campos de `CTRL`

| Bit | Campo | Descripción |
|---|---|---|
| 0 | `RUN` | 1 = consume la FIFO (reproduciendo); 0 = retiene las muestras (pausa) |
| 1 | `FLUSH` | Escribir 1 vacía la FIFO y borra el historial del filtro |
| 2 | `TIME_CLR` | Escribir 1 pone en cero `PLAYED`, `TIME`, `UNDERRUN` y `OVERFLOW` |
| 3 | `SEL_SRC` | 0 = filtro según SW1..SW0; 1 = filtro según `FILTER` |
| 5:4 | `FILTER` | Filtro cuando `SEL_SRC = 1` |
| 8 | `HEX_EN` | 1 = displays encendidos |

### Campos de `STATUS`

| Bit | Campo |
|---|---|
| 1:0 | Filtro activo |
| 2 | FIFO vacía |
| 3 | FIFO llena |
| 4 | `RUN` |
| 5 | Motor DSP ocupado |
| 9:8 | SW1..SW0 sincronizados |

### Filtros

| SW1 SW0 | Código | Filtro |
|---|---|---|
| 0 0 | 0 | Bypass (sin procesamiento) |
| 0 1 | 1 | Pasa-bajos FIR 1 kHz |
| 1 0 | 2 | Pasa-altos FIR 2 kHz |
| 1 1 | 3 | Pasa-banda FIR 300–3400 Hz |

127 taps, ventana Hamming, coeficientes Q1.15 generados por [`tools/filters.py`](../tools/filters.py). Respuesta: [`img/filtros_respuesta.png`](img/filtros_respuesta.png).

## Secuencias de software

| Acción | Escrituras |
|---|---|
| Inicio | Leer `ID`; `CTRL = HEX_EN \| FLUSH \| TIME_CLR`; `VOLUME` según ADC |
| Play de una pista | `TRACK = n`; precargar `DATA` hasta llenar; `CTRL = HEX_EN \| RUN` |
| Reproducción | Mientras haya pista: escribir `FIFO_SPACE` muestras en `DATA` |
| Pausa / continuar | `CTRL` con `RUN = 0` / `RUN = 1` (la FIFO conserva las muestras) |
| Stop | `CTRL = HEX_EN \| FLUSH \| TIME_CLR` |
| Cambio de pista | `CTRL = HEX_EN \| FLUSH \| TIME_CLR`, luego secuencia de play |
| Fin de pista | Al terminar el archivo, esperar `STATUS.FIFO vacía` y pasar a la siguiente |

## Interfaz con el Audio Core

`audio_proc` tiene un maestro Avalon-MM (`m0`, 32 bits, con `waitrequest`) conectado solo al esclavo del Audio Core, configurado en modo memory-mapped con muestras de 32 bits a 48 kHz:

1. Lee `FIFOSPACE` (`0x4`) y toma como crédito el mínimo entre `WSLC` (`[31:24]`) y `WSRC` (`[23:16]`). Si es 0, espera 256 ciclos antes de volver a leer.
2. Por cada muestra escribe `LEFTDATA` (`0x8`) y luego `RIGHTDATA` (`0xC`) con la muestra de 16 bits en `[31:16]`.
3. Un par iniciado siempre se completa, aunque llegue `FLUSH`, para no desalinear los canales.

El Nios V también puede escribir directamente en el Audio Core; el programa de prueba lo usa para aislar fallas del codec de las de `audio_proc`.

## PIO de la pantalla OLED

PIO bidireccional de 2 bits. El registro de datos se deja en 0 y cada línea se controla con su bit de dirección: 1 la lleva a bajo y 0 la libera para que la resistencia de pull-up del módulo la suba, como exige I2C. La lectura del registro de datos devuelve el nivel real de las líneas, que se usa para el ACK.

| Offset | Registro | Uso |
|---|---|---|
| `0x0` | `DATA` | Escritura: siempre 0. Lectura: nivel de SDA (bit 0) y SCL (bit 1) |
| `0x4` | `DIRECTION` | Bit en 1: línea en bajo; bit en 0: línea liberada |

| Señal | Pin del header GPIO 0 | Pin de la FPGA | Módulo OLED |
|---|---|---|---|
| SDA | 1 | `PIN_AC18` | SDA |
| SCL | 2 | `PIN_Y17` | SCL |
| 3,3 V | 29 | — | VCC |
| GND | 30 | — | GND |
