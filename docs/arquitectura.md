# Arquitectura y partición hardware/software

**Issue:** ARC-01 · **Estado:** arquitectura implementada y verificada en DE1-SoC.

## Metodología de co-diseño hardware/software

El diseño del SoC siguió una metodología sistemática en seis fases orientada a reducir riesgos de integración y justificar cuantitativamente cada decisión de partición:

```mermaid
flowchart LR
    F1["1. Especificación y<br/>restricciones (WM8731,<br/>bare metal, <10 s)"] --> F2["2. Modelo matemático<br/>y referencia bit-exacta<br/>(Python Q1.15)"]
    F2 --> F3["3. Exploración del<br/>espacio de diseño y<br/>partición HW/SW"]
    F3 --> F4["4. Verificación aislada<br/>RTL (testbench) y SW<br/>(87 pruebas en host)"]
    F4 --> F5["5. Integración en<br/>3 etapas en la<br/>DE1-SoC"]
    F5 --> F6["6. Validación autónoma<br/>(SD, arranque, métricas<br/>Quartus/PowerPlay)"]
```

1. **Análisis del problema y restricciones físicas:** El códec WM8731 opera con reloj maestro fijo `MCLK = 12,288 MHz` generado por `audio_pll`, lo que define una frecuencia nativa de `48 kHz` y excluye `16 kHz` de forma directa; cambiar dinámicamente a `44,1 kHz` exigiría otro PLL o reconfiguración por I2C entre pistas. Asimismo, el HPS corre Linux sin garantías de tiempo real estricto, por lo que los picos de latencia del planificador deben absorberse mediante una FIFO de hardware.
2. **Modelado matemático de referencia:** Antes de escribir Verilog o código C para placa, se construyó en Python un modelo bit-exacto del datapath (`tools/filters.py`, `tools/gen_vectors.py`) que fija la aritmética Q1.15, el redondeo y la saturación.
3. **Exploración de alternativas y partición:** Se evaluaron compromisos (*trade-offs*) de procesador, topología FIR, interfaz de visualización, remuestreo y volumen.
4. **Verificación aislada previa a la integración:** El IP `audio_proc` se validó en solitario contra el modelo bit-exacto (90 verificaciones en Icarus Verilog y Questa), mientras que la lógica de negocio en C se verificó en host con `audio_out_t` simulado (87 verificaciones).
5. **Integración incremental por etapas:** Se validaron por separado el plano FPGA+Nios V (`bringup`), el plano HPS+buzón y finalmente la pantalla OLED y el arranque autónomo.
6. **Validación en placa y perfilado de recursos:** Se midieron tiempos de arranque desde microSD y se estructuró la extracción de recursos/consumo desde Quartus y PowerPlay.

### Análisis del arranque autónomo y dimensionamiento de memoria

- **Dimensionamiento de la FIFO (`4096 × 32` bits):** A `48 000` muestras estéreo por segundo, la FIFO de `audio_proc` ofrece un colchón temporal de $4096 / 48000 \approx 85,33\text{ ms}$, suficiente para absorber pausas del bucle de usuario en Linux (`nanosleep` de `2 ms` más lecturas de bloque de microSD) sin producir *underruns*.
- **Configuración de la FPGA en arranque autónomo (`MSEL = 01010` vs. `10010`):** Se investigó e intentó inicialmente configurar la FPGA desde la memoria flash EPCQ de la tarjeta (`MSEL = 10010`): aunque la grabación y verificación por JTAG completaban correctamente, la revisión de placa disponible incorpora una flash de 128 Mbit que permanece atascada en `configuration phase` al encender. Como solución robusta y mantenible, se adoptó `MSEL = 01010` (FPP ×32 con compresión), donde U-Boot carga `reproductor.rbf` desde la partición FAT de la microSD antes de lanzar el kernel Linux. Esto además permite actualizar el bitstream copiando un único archivo.

## Diagrama de bloques

```mermaid
flowchart LR
    subgraph HPS["HPS: ARM Cortex-A9, Linux mínimo (plano de datos)"]
        SD[("microSD<br/>WAV")] --> APP["player<br/>catálogo · WAV · remuestreo · estados"]
    end
    subgraph FPGA["FPGA: sistema Platform Designer"]
        NV["Nios V/m bare metal<br/>(plano de control)"]
        MB["Buzón<br/>memoria compartida"]
        AP["audio_proc<br/>FIFO · FIR · volumen · tiempo"]
        AC["Audio Core<br/>(memory-mapped)"]
        CFG["Audio and Video Config"]
        KEY["PIO KEY<br/>edge capture + IRQ"]
        ADC["ADC Controller"]
        PIO["PIO bidireccional<br/>I2C en colector abierto"]
    end
    APP -- "puente LW: muestras" --> AP
    APP <-- "puente LW" --> MB <--> NV
    KEY -- "IRQ" --> NV
    NV --> ADC
    NV -- "volumen" --> AP
    NV --> PIO --> DISP[["Pantalla OLED<br/>SSD1306 128x64"]]
    SDCARD[("microSD:<br/>reproductor.rbf")] -. "U-Boot configura la FPGA" .-> FPGA
    AP -- "maestro Avalon-MM" --> AC --> OUT(("LINE OUT"))
    CFG -.-> AC
    SW[["SW1..SW0"]] --> AP
    AP --> HEX[["HEX5..HEX0"]]
    POT[["Potenciómetro"]] --> ADC
```

## Partición

| Función | Dónde | Motivo |
|---|---|---|
| SD y sistema de archivos | HPS (Linux) | Obligatorio. Linux monta la SD y evita escribir un controlador. |
| Parseo WAV, metadatos y catálogo | HPS | Formato de longitud variable sin requisito de tiempo real; código probado en PC. |
| Conversión 8/16/44,1 kHz → 48 kHz | HPS | El codec opera a una frecuencia fija: el WM8731 no ofrece 16 kHz y 44,1 kHz requiere otro MCLK. Con una sola frecuencia en FPGA basta un juego de coeficientes por filtro, el tiempo tiene una base fija y el cambio de pista no reconfigura el codec. |
| Envío de muestras a `audio_proc` | HPS | El HPS ya tiene el archivo abierto; una escritura de 32 bits por muestra estéreo por el puente LW. |
| Botones | PIO con IRQ + ISR en Nios V | Obligatorio por interrupciones. En bare metal la ISR se registra con `alt_ic_isr_register`, la única función HAL permitida, sin depender del kernel de la imagen Linux. |
| Volumen | Nios V lee el ADC; multiplicador en `audio_proc` | El escalamiento y la saturación quedan en el mismo datapath del filtro. |
| Pantalla externa | OLED SSD1306 por I2C, manejada por el Nios V con un PIO de 2 bits | Recibe los metadatos por el buzón y no compite con el envío de muestras del HPS. El I2C por software solo necesita un PIO bidireccional y la imagen ocupa 1 KB en la RAM del Nios V; un monitor VGA requería un buffer de video en la FPGA, que ya usa el 72 % de sus bloques de RAM. |
| Arranque autónomo | U-Boot carga `reproductor.rbf` desde la microSD (MSEL = 01010) + servicio de Linux | La FPGA queda configurada antes del kernel y el Nios V arranca desde su RAM inicializada en el bitstream; Linux solo habilita el puente y lanza el reproductor. Se probó configurar desde la flash de la placa (MSEL = 10010): la grabación y su verificación funcionan, pero esta revisión trae una flash de 128 Mbit que no configura la FPGA (queda en `configuration phase`). Con el `.rbf` en la SD además se actualiza el diseño copiando un archivo. |
| FIFO de muestras | `audio_proc` | 4096 muestras = 85 ms a 48 kHz; absorbe la variación de planificación de Linux. |
| Tres filtros FIR | `audio_proc` | Al menos uno debe ser HDL propio; un motor MAC secuencial con tres bancos de coeficientes implementa los tres con 2 multiplicadores MAC y control de volumen (6 bloques DSP totales en síntesis). |
| Selección de filtro | `audio_proc` lee SW1..SW0 | El cambio aplica en la siguiente muestra. |
| Tiempo MM:SS en 7 segmentos | `audio_proc` | Obligatorio. Cuenta las muestras escritas en el Audio Core: la pausa congela el tiempo sin intervención del software. |
| Salida al codec | Maestro Avalon-MM en `audio_proc` | El Audio Core se usa en modo memory-mapped, la configuración que FPGAcademy usa en sus sistemas para la DE1-SoC; el módulo lee `FIFOSPACE` y escribe izquierda/derecha. |

## Decisión sobre Nios V

Se usa un Nios V/m como plano de control en bare metal. Motivos:

1. El enunciado pide demostrar programación **Bare Metal**; el HPS corre Linux.
2. Atender los botones por interrupción desde Linux requiere un controlador de kernel o UIO, que dependen de la imagen de la SD. En el Nios V la ISR se registra con HAL según la excepción que autorizó el profesor.
3. El flujo Nios V/m con Quartus 25.1, `niosv-bsp`/`niosv-app` y Questa ya está validado en el Taller 09.

## Etapas de integración

| Etapa | Contenido | Prueba en la placa |
|---|---|---|
| 1 | Nios V/m, `audio_proc`, Audio Core, configuración del codec, PIO de botones, ADC | Programa `bringup`: tono por LINE OUT, filtros con switches, IRQ de botones, volumen con potenciómetro, tiempo en HEX |
| 2 | HPS con puente LW y buzón | HPS lee `ID` de `audio_proc` y reproduce un WAV de la SD |
| 3 | Pantalla OLED y arranque autónomo | Metadatos, pista N/total, estado, tiempo, filtro y volumen en la OLED; la placa arranca sola desde la microSD en menos de 10 s |

## Alternativas y análisis de *trade-offs*

### Arquitectura de procesamiento (plano de datos y plano de control)

| Alternativa | Ventajas | Limitaciones | Decisión |
|---|---|---|---|
| Solo HPS (Linux) | Un único ejecutable; acceso nativo a SD | Atender `KEY3..0` por IRQ requiere módulo de kernel o UIO dependiente de la imagen SD; no ejercita bare metal ni Nios V | No. |
| Solo Nios V/m (bare metal) | Control determinista y bare metal puro | Escribir controlador SD/FAT32 y decodificación fluida en soft-core de 50 MHz consume mucha RAM y esfuerzo | No. |
| **HPS (datos) + Nios V/m (control) + `audio_proc`** | Linux maneja SD/WAV/remuestreo; Nios V en bare metal atiende IRQ, ADC y OLED; buzón de 4 KB desacopla ambos planos | Requiere sincronización inter-procesador sin bloqueos (`mailbox_t`) | **Sí.** |

### Filtro DSP (`audio_proc_fir`)

| Alternativa | Recursos | Latencia de cambio | Decisión |
|---|---|---|---|
| FIR en software (ARM) | 0 bloques DSP; ~12 M MAC/s de CPU para 127 taps estéreo | Hasta 85 ms: las muestras en la FIFO ya están filtradas | No: el enunciado exige al menos uno en HDL. |
| FIR paralelo en HDL | ≥ 127 multiplicadores por canal; el 5CSEMA5 tiene 87 bloques DSP | 1 ciclo | No: no cabe y a 48 kHz no hace falta. |
| **FIR secuencial en HDL** | **2 mult. MAC + etapa vol. (6 bloques DSP), 2 M10K (`u_fir`)** | **1 muestra (20,8 µs)** | **Sí.** |
| IP FIR Compiler | — | — | No permitido por el enunciado. |

### Interfaz de visualización externa

| Alternativa | Consumo de memoria FPGA | Pines / Bus | Decisión |
|---|---|---|---|
| Monitor VGA con Pixel Buffer | Requiere framebuffer de video en M10K (el diseño ya usa 72 % de bloques M10K) | DAC VGA dedicado | No: compite por RAM M10K con el Nios V. |
| LCD paralelo alfanumérico | Mínimo (solo texto sin barra de progreso) | 6–11 pines GPIO | No: menor densidad de información. |
| **OLED SSD1306 (128×64)** | **0 M10K extra; 2 × 1 KB en la RAM existente del Nios V** | **2 pines (`GPIO_0[1:0]`, I2C en colector abierto)** | **Sí.** |

### Frecuencia de muestreo y control de volumen

| Decisión | Alternativa descartada | Opción elegida | Justificación |
|---|---|---|---|
| Soporte 8 / 16 / 44,1 kHz | Reconfigurar PLL/WM8731 y almacenar 3× bancos de coeficientes | **Remuestreo lineal Q32.32 en HPS a 48 kHz fijos** | Un único juego de coeficientes por filtro, base de tiempo fija en `audio_proc` y transición sin clics entre pistas. |
| Control de volumen | Escalamiento en software antes de la FIFO | **Multiplicador Q1.15 en `audio_proc` post-FIR** | Respuesta inmediata en la siguiente muestra (20,8 µs en vez de esperar hasta 85,3 ms de vaciado de FIFO) y saturación unificada. |

## Presupuesto inicial

| Recurso | Uso | Motivo |
|---|---|---|
| Memoria del Nios V | 256 KB en M10K | Programa con HAL; el Taller 09 midió 95 KB para un programa mínimo con `printf`. |
| FIFO de `audio_proc` | 4096 × 32 bits | 85 ms de margen frente a la planificación de Linux. |
| Ciclos por muestra en `audio_proc` | ~135 de 1041 disponibles (50 MHz / 48 kHz) | El motor MAC usa el 13 % del tiempo. |
