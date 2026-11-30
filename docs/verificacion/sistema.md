# Validación del sistema completo en la placa

**Issues:** QA-01, QA-02, QA-03, QA-04, CTL-02, ARC-04 · **Fecha de las corridas:** 2026-11-29 · **Registros:** [`placa_hps_etapa4.log`](placa_hps_etapa4.log) (consola serie del HPS) y [`placa_niosv_etapa4.log`](placa_niosv_etapa4.log) (JTAG UART del Nios V).

## Escenario (QA-01)

| Elemento | Configuración |
|---|---|
| Placa | DE1-SoC, SW10 (MSEL) = `01010`, microSD preparada con `tools/preparar_sd.sh` |
| Canciones | 12 pistas reales convertidas con `tools/preparar_canciones.sh`: 8 a 44,1 kHz estéreo, 2 a 16 kHz estéreo y 2 a 8 kHz mono |
| Periféricos | Pantalla OLED en GPIO 0, potenciómetro en ADC_IN0, amplificador PAM y parlante en LINE OUT |
| Consolas | UART del HPS a 115 200 baudios (PuTTY, en Windows); JTAG UART del Nios V con `juart-terminal` (en la VM) |
| Diseño | El de la etapa 3: `reproductor.rbf` de la compilación del 27 nov y el reproductor con el informe de la FIFO por pista |

Flujo verificado de punta a punta:

1. La SD se lee en el HPS.
2. Se interpreta el WAV y se remuestrea a 48 kHz.
3. Las muestras entran a la FIFO de `audio_proc` y pasan por el filtro FIR elegido con SW1..SW0 y por el volumen del potenciómetro.
4. El Audio Core las envía a LINE OUT.
5. Los botones llegan por interrupciones al Nios V.
6. La OLED muestra el estado, y los 7 segmentos muestran el tiempo y la pista.

En todas las corridas se respetaron las restricciones del profesor (sección *Restricciones del profesor* de [`diseno-software.md`](../diseno-software.md)).

### Cómo reproducirlo

1. Preparar la SD como en el README (*Preparar la microSD*) y encender la placa sin PC.
2. Abrir la consola serie y entrar con `root`. Esta foto del sistema se toma al inicio y al final de la corrida:
   ```sh
   cat /proc/uptime; P=$(pidof reproductor); grep -E 'VmPeak|VmHWM|VmRSS' /proc/$P/status; free; cat /proc/loadavg
   ```
3. Con el USB-Blaster en la PC, abrir `juart-terminal`.
4. Presionar cada botón 5 veces, en el orden KEY1, KEY0, KEY3, KEY2.
5. Recorrer SW1..SW0 y el potenciómetro.
6. Dejar que la lista suene completa.

### Registro de fallas corregidas

| # | Síntoma | Causa | Corrección | Etapa |
|---|---|---|---|---|
| 1 | Quartus reportaba Critical Warnings por pines del HPS sin ubicación | Las señales `HPS_DDR3_*` exportadas por el sistema no tenían pines ni estándar de E/S | Se asignaron en `reproductor.qsf` los pines y el estándar SSTL-15 de la DDR3 de la DE1-SoC | 2 |
| 2 | Violación de hold en el análisis de tiempos | El fitter no priorizaba hold en todas las esquinas | `OPTIMIZE_HOLD_TIMING "ALL PATHS"`, `OPTIMIZE_MULTI_CORNER_TIMING ON` y `ROUTER_TIMING_OPTIMIZATION_LEVEL MAXIMUM`; hold final +0,015 ns | 2 |
| 3 | El HPS se congelaba al ejecutar el reproductor después de reiniciar | Acceder al puente LW sin el diseño cargado en la FPGA bloquea el bus del HPS | `sd/iniciar.sh` espera a que la FPGA esté en `user mode` antes de habilitar el puente y lanzar el reproductor | 3 |
| 4 | La OLED quedaba en negro | Estaba cableada a los pines 31 y 32 del GPIO 0, pero el diseño usa `GPIO_0[1:0]` | Se cableó a los pines 1 (SDA) y 2 (SCL), con alimentación en los pines 29 y 30; quedó documentado en el README | 3 |
| 5 | La placa no arrancaba sola desde la flash de configuración | La flash de esta revisión (128 Mbit, ID 0x18) se graba y se verifica, pero la FPGA queda en `configuration phase` con MSEL `10010`, también con el bitstream comprimido | U-Boot carga `reproductor.rbf` desde la partición FAT y configura la FPGA (MSEL `01010`) | 3 |
| 6 | `tools/preparar_sd.sh` terminaba sin mensaje | Con `set -o pipefail`, `findmnt` devuelve error si la partición no está montada | Se toleró ese código de salida al desmontar | 3 |

## Tiempo de arranque (QA-02, ARC-04)

**Método:**
- **Total:** cronómetro desde que se presiona el botón de encendido hasta que la OLED muestra la pista `01/12`, con la placa apagada al inicio y sin la PC.
- **Fases:** salen de la consola serie, con las lecturas que imprime U-Boot y la línea `[arranque]` del reproductor (`/proc/uptime` cuando queda listo).

| Arranque | Total (cronómetro) |
|---|---|
| 1 | 7,00 s |
| 2 | 6,80 s |
| 3 | 6,88 s |
| **Promedio** | **6,89 s** (requisito: < 10 s) |

Fases medidas en los 8 arranques del registro:

| Fase | Mínimo | Máximo |
|---|---|---|
| U-Boot lee `reproductor.rbf` (2 903 972 B) y configura la FPGA | 0,979 s de lectura | 0,980 s de lectura |
| U-Boot lee `zImage` (3 809 104 B) | 1,284 s | 1,285 s |
| Inicio del kernel → reproductor listo | 2,25 s | 3,36 s |

En 7 de los 8 arranques el reproductor quedó listo entre 2,25 y 2,47 s después de iniciado el kernel; el arranque de 3,36 s también cumple el requisito. La imagen arranca en modo mínimo: no tiene interfaz gráfica, los servicios de red, SSH, servidor web y demostración están desactivados, y la aplicación inicia sin interacción.

## Latencia de los controles (CTL-02)

**Método:**
- El Nios V guarda `mtime` (50 MHz) en la ISR del botón.
- Cuando el HPS retira el comando del buzón, imprime la diferencia. El HPS ejecuta el comando en la misma iteración de su lazo de 2 ms.
- Se presionó cada botón 5 veces y KEY1 una vez más al final (21 pulsaciones).

| Botón | Lecturas | Mínimo | Máximo | Promedio |
|---|---|---|---|---|
| KEY1 reproducir/pausa | 5 | 0,436 ms | 1,686 ms | 1,185 ms |
| KEY0 siguiente | 5 | 0,348 ms | 1,446 ms | 0,918 ms |
| KEY3 anterior | 5 | 0,109 ms | 13,868 ms | 3,649 ms |
| KEY2 stop | 5 | 0,284 ms | 2,062 ms | 1,112 ms |
| **Todas** | **20** | **0,109 ms** | **13,868 ms** | **1,716 ms** |

- **Requisito:** < 200 ms. La peor lectura (13,9 ms) queda 14 veces por debajo.
- **Rebotes:** cada pulsación produjo exactamente una línea de estado en el HPS. Hubo 21 acciones para 21 pulsaciones, sin acciones repetidas; los botones tienen antirrebote por Schmitt trigger en la placa.
- **Lectura incompleta:** una de las 21 líneas quedó cortada en la consola JTAG. La consola no bloquea al Nios V y descarta caracteres si su FIFO de 64 B se llena, por eso algunas líneas del registro aparecen incompletas.

## Reproducción prolongada (QA-03)

**Método:** la lista completa de 12 pistas sonó sin intervención, desde un arranque hasta `[Detenido] pista 1/12`. Al terminar cada pista, el HPS lee los contadores de `audio_proc` antes de borrarlos (`TIME_CLR`) e imprime una línea `[audio]`.

| Pista | Frecuencia | Reproducido | FIFO vacía | Escrituras descartadas |
|---|---|---|---|---|
| 1 | 44,1 kHz | 329,0 s | 1 | 0 |
| 2 | 44,1 kHz | 158,2 s | 1 | 0 |
| 3 | 44,1 kHz | 481,0 s | 1 | 0 |
| 4 | 44,1 kHz | 207,9 s | 1 | 0 |
| 5 | 44,1 kHz | 161,1 s | 1 | 0 |
| 6 | 44,1 kHz | 190,7 s | 1 | 0 |
| 7 | 44,1 kHz | 199,3 s | 1 | 0 |
| 8 | 44,1 kHz | 238,6 s | 1 | 0 |
| 9 | 16 kHz | 278,5 s | 1 | 0 |
| 10 | 16 kHz | 31,7 s | 1 | 0 |
| 11 | 8 kHz | 271,4 s | 1 | 0 |
| 12 | 8 kHz | 103,0 s | 1 | 0 |
| **Total** | | **2 650,4 s (44 min 10 s)** | | **0** |

- **Por qué hay una FIFO vacía por pista:** la FIFO de `audio_proc` se vacía una vez al final de cada pista, cuando el HPS deja de escribir y el filtro entrega la última muestra. Es el comportamiento esperado.
- **Durante la reproducción:** la FIFO nunca se vació ni se descartó una escritura.
- **Al cambiar de pista:** los cambios hechos con los botones dieron `FIFO vacia 0`.
- **Sin reinicios ni cortes:** el registro no muestra un nuevo arranque de U-Boot ni `termino con error` durante la corrida, y el catálogo se cargó una sola vez.

## Memoria, buffers y procesador (QA-04)

| Medición | Resultado |
|---|---|
| `VmPeak` / `VmHWM` / `VmRSS` del reproductor | 2800 kB / 304 kB / 304 kB en los tres arranques donde se midió (160, 303 y 362 s de uptime) |
| Tamaño virtual del reproductor (`top`, 84 muestras durante las 21 pulsaciones y 10 cambios de pista) | 2800 kB constante: no crece al abrir y cerrar archivos |
| Memoria del sistema sin caché de archivos | 7,8–8,3 MB de 1 GB |
| CPU (`top`) | 95–100 % libre; el reproductor usa 0–2 % (1 % en 60 de las 84 muestras) |

En la reproducción no hay memoria dinámica: `catalog_t` y `player_t` son estáticos, y solo el catálogo usa `strdup` al arrancar. Lo único que reserva memoria durante la reproducción es la biblioteca de C al abrir y cerrar cada archivo, y el tamaño constante confirma que se libera.

### Presupuesto de memoria

| Buffer | Tamaño | Margen medido o calculado |
|---|---|---|
| FIFO de `audio_proc` | 4096 × 32 bits (16 KB, 16 M10K) | 85 ms de audio a 48 kHz; el HPS la recarga cada 2 ms, así que tolera unas 40 iteraciones sin escribir. En 44 min no se vació durante una pista |
| FIFOs del Audio Core | 128 muestras por canal (4 M10K para entrada y salida) | 2,7 ms; el maestro de `audio_proc` solo escribe con crédito de `FIFOSPACE` |
| Bloque de lectura del HPS (`player_t`) | 1024 tramas de entrada y su salida a 48 kHz, 28 808 B | Una lectura de la SD equivale a 23 ms (44,1 kHz) a 128 ms (8 kHz) de audio |
| Buzón | 304 B de 4 KB | 16 comandos en cola; el Nios V encola uno por pulsación |
| RAM del Nios V | 117 656 B de 256 KB (44,9 %) | Programa, framebuffer de la OLED (2 × 1 KB) y pila |
| Bloques M10K de la FPGA | 286 de 397 (72 %) | La RAM del Nios V ocupa 256; `audio_proc` 18 (FIFO y coeficientes) |

**Colisiones MMIO:**
- **Direcciones:** Platform Designer asigna rangos sin solapamiento ([`mapa-registros.md`](../mapa-registros.md)).
- **Registros de `audio_proc`:** cada uno tiene un solo escritor. El HPS escribe `DATA`, `CTRL` y `TRACK`; el Nios V escribe `VOLUME`; los demás solo se leen.
- **Buzón:** cada campo tiene un solo escritor. El Nios V escribe la cabeza de la cola de comandos y el HPS escribe la cola, el estado y el latido.
- **Resultado:** los registros de prueba no muestran escrituras descartadas ni `audio_proc no responde`.

**Optimización:**
- **FIFO:** los 85 ms bastaron, sin un solo vacío dentro de una pista en 44 min, así que no se agrandó.
- **Recurso que más ocupa:** la RAM del Nios V, con 256 de los 286 M10K usados. Como el programa ocupa el 45 %, se puede reducir a 128 KB si un extra necesita bloques de memoria.
