# Diseño del hardware personalizado: `audio_proc`

**Issue:** DOC-03 · **RTL:** [`fpga/ip/audio_proc/`](../fpga/ip/audio_proc/) · **Componente de Platform Designer:** [`audio_proc_hw.tcl`](../fpga/ip/audio_proc/audio_proc_hw.tcl) · **Registros:** [mapa-registros.md](mapa-registros.md) · **Verificación aislada:** [verificacion/audio_proc.md](verificacion/audio_proc.md)

`audio_proc` es el plano de procesamiento del reproductor. Hace cinco cosas:
- Recibe del HPS muestras PCM estéreo de 16 bits a 48 kHz y las guarda en una FIFO.
- Aplica uno de tres filtros FIR propios (o bypass) y el volumen.
- Escribe el resultado en el Audio Core por un maestro Avalon-MM propio.
- Cuenta el tiempo reproducido.
- Maneja los seis displays de 7 segmentos.

## Justificación técnica

| Decisión | Motivo |
|---|---|
| Filtros en hardware propio | El enunciado exige al menos un filtro DSP en HDL propio, sin IP de filtrado. Los tres comparten el mismo motor, así que agregar el segundo y el tercero solo cuesta coeficientes en RAM |
| Motor MAC secuencial, 1 multiplicador por canal | Un FIR de 127 taps estéreo a 48 kHz necesita 12,3 M MAC/s. A 50 MHz hay 1041 ciclos por muestra y el motor usa 138, así que no hace falta paralelizar. Un FIR paralelo necesitaría ≥ 127 multiplicadores por canal y el dispositivo tiene 87 bloques DSP |
| Filtro después de la FIFO | El filtro se elige al procesar cada muestra, así que un cambio de SW1..SW0 se oye en la siguiente muestra (21 µs) más la FIFO del Audio Core (128 muestras, 2,7 ms), muy por debajo de los 100 ms pedidos. Si el filtro estuviera antes de la FIFO, el cambio esperaría a que salieran hasta 85 ms de muestras ya filtradas |
| FIFO de 4096 muestras | 85 ms de margen ante la planificación de Linux, que escribe cada 2 ms; ocupa 16 M10K |
| Volumen en el mismo datapath | Un multiplicador Q1.15 con redondeo y saturación después del FIR: el potenciómetro actúa en la siguiente muestra y nunca recorta |
| Maestro Avalon-MM hacia el Audio Core | El Audio Core se usa en modo memory-mapped, como en el DE1-SoC Computer. El módulo pide crédito con `FIFOSPACE` y nunca escribe con las FIFOs del codec llenas, sin depender del software |
| Tiempo por conteo de muestras | Cuenta las muestras que realmente se escribieron en el codec, así que la pausa congela el tiempo y el tiempo coincide con el audio sin un temporizador aparte |
| 7 segmentos en el módulo | Requisito del enunciado; el tiempo ya está en el módulo, así que no hace falta otro periférico ni software |
| Registros de diagnóstico (`UNDERRUN`, `OVERFLOW`, `PLAYED`) | Permiten medir la estabilidad del flujo en la placa (QA-04) sin instrumentación externa |

## Interfaces

Parámetros: `FIFO_AW = 12` (4096 muestras) y `FS_HZ = 48000` (divisor del tiempo). La simulación usa 6 y 8 para ejercitar FIFO llena y acarreos de minutos.

| Interfaz | Señales | Tipo | Conexión en el sistema |
|---|---|---|---|
| Reloj y reset | `clk`, `reset` | 50 MHz, reset síncrono | `clk_50`, reset del sistema |
| `s0` | `avs_address[3:0]`, `avs_read`, `avs_write`, `avs_writedata[31:0]`, `avs_readdata[31:0]` | Esclavo Avalon-MM, palabras de 32 bits, latencia de lectura 1, sin `waitrequest` | Nios V (`0xFF200000`) y puente LW del HPS (offset `0x00000`) |
| `m0` | `avm_address[3:0]`, `avm_read`, `avm_write`, `avm_writedata[31:0]`, `avm_readdata[31:0]`, `avm_waitrequest` | Maestro Avalon-MM con `waitrequest` | Solo el esclavo del Audio Core |
| Switches | `coe_sw[1:0]` | Conduit, entrada asíncrona | SW1..SW0 |
| Displays | `coe_hex0` … `coe_hex5` (7 bits cada uno) | Conduit, segmentos activos en bajo | HEX0..HEX5 |

## Diagrama de bloques

```mermaid
flowchart LR
    S["Esclavo Avalon-MM s0<br/>14 registros"] -->|DATA| F["FIFO<br/>4096 × 32 bits<br/>(M10K)"]
    S -->|CTRL, VOLUME,<br/>COEF_ADDR/DATA| R["Registros de control"]
    SW["SW1..SW0"] --> SY["Sincronizador<br/>2 etapas"] --> MX{"SEL_SRC"}
    R --> MX
    F -->|pop| E["Control del motor<br/>IDLE / LOAD / WAIT"]
    E -->|start| FIR
    MX -->|filtro| FIR
    subgraph FIR["Motor FIR estéreo (audio_proc_fir)"]
        direction TB
        H["Historial L y R<br/>128 × 16 bits"] --> MAC["2 MAC 16×16<br/>acumuladores de 40 bits"]
        C["Coeficientes Q1.15<br/>4 bancos × 128"] --> MAC
        MAC --> RS["Redondeo y<br/>saturación a 16 bits"]
        RS --> V["× VOLUME (Q1.15)<br/>redondeo y saturación"]
    end
    FIR --> W["Escritor<br/>IDLE / RD / WL / WR / BACKOFF<br/>créditos de FIFOSPACE"]
    W --> M["Maestro Avalon-MM m0"] --> AC["Audio Core<br/>LEFTDATA / RIGHTDATA"]
    W -->|muestra escrita| T["PLAYED, TIME (BCD)<br/>UNDERRUN, OVERFLOW"]
    T --> D["Decodificador<br/>7 segmentos"] --> HEX["HEX3..HEX0 MM:SS<br/>HEX5..HEX4 pista"]
    R -->|TRACK| D
```

| Bloque | Archivo | Función |
|---|---|---|
| Registros y esclavo | `audio_proc.v` | Decodifica los 14 registros; `FLUSH` y `TIME_CLR` son pulsos de escritura |
| FIFO | `audio_proc_fifo.v` | FIFO síncrona con lectura registrada; `count`, `empty`, `full`; `FLUSH` la vacía en un ciclo |
| Control del motor | `audio_proc.v` | Saca una muestra si `RUN = 1`, hay datos, el motor está libre y el resultado anterior ya pasó al escritor |
| Motor FIR | `audio_proc_fir.v` | Historial circular de 128 posiciones por canal, 4 bancos de coeficientes (banco 0 sin uso: bypass), pipeline lectura → producto → acumulación |
| Escritor | `audio_proc.v` | Lee `FIFOSPACE`, toma el mínimo de los dos canales como crédito y escribe izquierda y derecha; con crédito 0 espera 256 ciclos antes de releer |
| Tiempo y estadísticas | `audio_proc.v` | `PLAYED` por muestra escrita; segundos y minutos en BCD cada `FS_HZ` muestras; flanco de FIFO vacía con `RUN = 1` → `UNDERRUN`; escritura con FIFO llena → `OVERFLOW` |
| 7 segmentos | `audio_proc.v` | Decodificador BCD a segmentos activos en bajo; pista 0 o `HEX_EN = 0` apagan los displays |

## Datapath

Para el banco `b` = 1, 2 o 3, con `x` la muestra de 16 bits con signo y `h` los coeficientes Q1.15:

```
y[n] = sat16( ( Σ_{k=0}^{127} h_b[k] · x[n−k]  +  2^14 ) >> 15 )      acumulador de 40 bits
z[n] = sat16( ( y[n] · VOLUME  +  2^14 ) >> 15 )                     VOLUME Q1.15 sin signo, 0x8000 = 1,0
```

- **Bypass (banco 0):** `y[n] = x[n]`.
- **Acumulador:** 40 bits. 128 productos de 31 bits suman como máximo 38 bits, así que no se desborda.
- **Saturación:** recorta a ±32 767 en lugar de envolver. Ocurre con sobreoscilaciones del filtro sobre señales a escala completa (casos 5 y 6 de la verificación).
- **Coeficientes:**
  - Origen: [`tools/filters.py`](../tools/filters.py) diseña 127 taps con ventana Hamming.
  - Cuantización: a Q1.15, en la RAM a través de `audio_proc_coefs.vh`.
  - Cambio en ejecución: con `COEF_ADDR`/`COEF_DATA` sin recompilar (caso 8).

## Máquinas de estados

| Máquina | Estados | Transiciones |
|---|---|---|
| Control del motor (`eng`) | `IDLE` → `LOAD` → `WAIT` → `IDLE` | `pop` en `IDLE`; `LOAD` arranca el FIR con la muestra leída; `WAIT` termina con `done` y deja el resultado en `out_valid` |
| Motor FIR (`u_fir.state`) | `CLEAR` → `IDLE` → `MAC` → `DRAIN` → `SCALE` → `VOL` → `OUT` → `IDLE` | `CLEAR` borra el historial (128 ciclos tras reset o `FLUSH`); `MAC` recorre las 128 posiciones; `DRAIN` vacía el pipeline; en bypass `IDLE` pasa directo a `VOL` |
| Escritor (`wst`) | `IDLE`, `RD`, `BACKOFF`, `WL`, `WR` | Sin crédito: `RD` lee `FIFOSPACE` (`BACKOFF` si es 0). Con crédito: `WL` escribe izquierda y `WR` derecha, cada una hasta que baja `waitrequest`. Un par iniciado se completa aunque llegue `FLUSH` |

## Diagramas de tiempo

Generados de la simulación del testbench con [`tools/diagramas_tiempo.py`](../tools/diagramas_tiempo.py); el eje cuenta ciclos de 20 ns.

**Esclavo Avalon-MM.**
- **Lecturas:** cada lectura (`avs_read` durante un ciclo) entrega `avs_readdata` en el flanco siguiente (latencia 1). Con la FIFO llena se leen `FIFO_SPACE` = 0, `STATUS` = `0x8` (FIFO llena) y `OVERFLOW` = 6.
- **`FLUSH`:** la escritura de `CTRL` = `0x102` (`HEX_EN | FLUSH`) vacía la FIFO en el ciclo siguiente.
- **Después del `FLUSH`:** `FIFO_SPACE` vuelve a 64 y `STATUS` = `0x24` (FIFO vacía y motor ocupado mientras el FIR borra su historial).

![Diagrama de tiempo del esclavo](img/tiempo_registros.png)

**Procesamiento de una muestra.** Es el pasa-bajos, con el eje cortado entre los ciclos 11 y 132:

| Ciclo | Evento |
|---|---|
| 2 | `pop` saca la muestra |
| 3 | `LOAD` |
| 4 | `MAC` recorre las 128 posiciones hasta el ciclo 132 |
| 132–137 | `DRAIN`, `SCALE`, `VOL` y `OUT` |
| 138 | `done` |
| 139 | El resultado queda en `out_valid` |
| 140 | Pasa al escritor (`w_busy`); en el mismo ciclo sale la siguiente muestra de la FIFO, así que el cálculo de una muestra se superpone con la escritura de la anterior |

Entre muestras consecutivas hay 138 ciclos: el 13,3 % de los 1041 disponibles a 48 kHz.

![Diagrama de tiempo de una muestra](img/tiempo_muestra.png)

**Maestro hacia el Audio Core.**
1. Sin crédito, el escritor lee `FIFOSPACE`. El Audio Core simulado retiene la lectura dos ciclos con `waitrequest`, y `avm_read` y `avm_address` se mantienen estables mientras tanto.
2. Toma como crédito el mínimo de `WSLC` y `WSRC`.
3. Escribe `LEFTDATA` y luego `RIGHTDATA`; esta última también espera a que baje `waitrequest`.
4. Al completar el par, `sample_done` incrementa `PLAYED` y el contador de tiempo.

![Diagrama de tiempo del maestro](img/tiempo_audio_core.png)

## Recursos

| Recurso | `audio_proc` | Sistema completo | Fracción |
|---|---|---|---|
| ALMs | 511,8 | 4212 | 12,2 % |
| Registros | 672 | 5424 | 12,4 % |
| M10K | 18 (16 de la FIFO, 2 de coeficientes e historial) | 286 | 6,3 % |
| Bloques DSP | 6 (multiplicadores del FIR y del volumen) | 6 | 100 % |

Detalle por bloque y potencia en [recursos-potencia.md](recursos-potencia.md#módulo-propio-audio_proc).

## Reproducir

```bash
bash fpga/sim/audio_proc/run_iverilog.sh --vcd       # verificación aislada y volcado de señales
python3 tools/diagramas_tiempo.py fpga/sim/audio_proc/tb_audio_proc.vcd docs/img
```
