# Metodología de diseño del sistema

**Issue:** DOC-02 · Complementa [arquitectura.md](arquitectura.md), que tiene la partición final y el presupuesto inicial.

## Proceso

```mermaid
flowchart LR
    A["1. Análisis<br/>requisitos y restricciones"] --> B["2. Investigación<br/>IPs, placa, flujo Nios V"]
    B --> C["3. Propuestas<br/>de partición"]
    C --> D["4. Evaluación<br/>con métricas"]
    D --> E["5. Implementación<br/>por etapas"]
    E --> F["6. Verificación<br/>PC, simulación, placa"]
    F -->|medición fuera de objetivo<br/>o riesgo materializado| D
    F --> G["7. Validación<br/>del sistema"]
```

| Paso | Qué se hizo | Producto |
|---|---|---|
| 1. Análisis | Se extrajeron de la especificación los requisitos funcionales, las ubicaciones obligatorias (hardware, software o libre) y las metas medibles | 47 issues por código (ARC, FPGA, SD, AUD, DSP, CTL, PLAY, VOL, UI, QA, DOC, GIT, DEMO, EXTRA) y [requisitos.md](requisitos.md) |
| 2. Investigación | Documentación del Audio Core, ADC Controller, PIO, Platform Designer, Nios V, manual de la DE1-SoC e imagen Linux de Terasic; flujo del Taller 9 | Restricciones técnicas de la tabla siguiente |
| 3. Propuestas | Tres arquitecturas candidatas y, dentro de la elegida, alternativas por función | Tabla de propuestas y de decisiones |
| 4. Evaluación | Criterios: cumplimiento de restricciones, carga de tiempo real, latencia, recursos de la FPGA y riesgo de implementación | Partición en [arquitectura.md](arquitectura.md#partición) |
| 5. Implementación | Cuatro etapas, cada una probada en la placa antes de iniciar la siguiente | Una rama por funcionalidad, PR hacia `dev` |
| 6. Verificación | Pruebas en PC del software, simulación aislada del hardware propio y prueba de cada etapa en la placa | 87 + 90 verificaciones automáticas |
| 7. Validación | Mediciones de las metas de rendimiento con la placa sola | [verificacion/sistema.md](verificacion/sistema.md) |

## Análisis del problema

| Restricción o meta | Consecuencia para el diseño |
|---|---|
| Audio de 16 bits a 8, 16 y 44,1 kHz | El reloj del codec depende de la frecuencia; hay que fijar una o reconfigurarlo por pista |
| 48 000 muestras estéreo por segundo | Una muestra cada 20,8 µs: 1041 ciclos a 50 MHz. Un FIR de 128 taps estéreo son 12,3 M MAC/s |
| Al menos un filtro en HDL propio, sin IP de filtrado | El procesamiento de audio vive al menos en parte en la FPGA |
| Audio por la IP de audio, SD por el HPS | El dato fluye HPS → FPGA → codec; hace falta un puente de datos y un buffer |
| Botones por interrupción; Nios V sin HAL salvo interrupciones | Un procesador bare metal atiende los botones |
| Arranque < 10 s, botones < 200 ms, cambio de filtro < 100 ms, cambio de canción < 2 s | Metas que se miden al final ([sistema.md](verificacion/sistema.md)) |
| 5CSEMA5: 32 070 ALMs, 397 M10K, 87 DSP | La memoria embebida es el recurso escaso: la RAM del Nios V y las FIFOs compiten por los M10K |

## Investigación

| Fuente | Hallazgo | Efecto en el diseño |
|---|---|---|
| Audio Core for DE-Series Boards y WM8731 | FIFOs de 128 muestras por canal; modo memory-mapped con `FIFOSPACE`; frecuencia fijada al configurar el codec | Codec fijo a 48 kHz y conversión de frecuencia en el HPS; `audio_proc` escribe en el Audio Core con crédito de `FIFOSPACE` |
| ADC Controller | Auto-actualización de los 8 canales, 12 bits | El Nios V solo lee CH0, sin secuenciar conversiones |
| Embedded Peripherals (PIO) | Captura de flancos con IRQ | Un PIO de 4 bits con IRQ para KEY3..KEY0 |
| Manual de la DE1-SoC | Botones con antirrebote por Schmitt trigger; tabla de MSEL; pines del GPIO 0 | Sin antirrebote por software; MSEL `01010` para configurar desde el HPS; OLED en `GPIO_0[1:0]` |
| Taller 9 (Nios V/m, Quartus 25.1, Questa) | Flujo `niosv-bsp`/`niosv-app` validado | Se reutilizó el flujo y la plataforma base del Nios V |
| DE1-SoC Computer (FPGAcademy) | Direcciones convencionales de los periféricos | Se conservaron, lo que simplifica la depuración con material del curso |
| Imagen Linux de Terasic | Kernel 3.12, U-Boot 2013.01 con `fpga load` y `bootz` | Arranque autónomo con un `u-boot.scr` sin recompilar U-Boot ni el kernel |

## Propuestas de arquitectura

| Criterio | P1: todo en el HPS | P2: todo en el Nios V | **P3: HPS datos + DSP en FPGA + Nios V control** |
|---|---|---|---|
| Restricciones | ✖ Filtro en HDL obligatorio y botones por interrupción requieren hardware y un controlador de kernel | ✖ La SD debe manejarla el HPS | ✔ Todas |
| Carga de tiempo real | ARM con Linux: los 3 FIR (12,3 M MAC/s) compiten con la planificación | Nios V a 50 MHz: unos 4 ciclos por MAC, no alcanza | FIR en hardware: 138 de 1041 ciclos por muestra |
| Latencia de controles | Depende del planificador de Linux | Directa | ISR en el Nios V + buzón: medida ≤ 13,9 ms |
| Recursos de la FPGA | Mínimos | RAM grande para buffers de la SD | 13 % de ALMs, 72 % de M10K (la RAM del Nios V es la mayor parte) |
| Riesgo | Controladores para el kernel 3.12 de la imagen | Sistema de archivos FAT bare metal | Contrato HW/SW y buzón entre dos procesadores; mitigado con pruebas en PC y simulación |
| **Decisión** | Descartada | Descartada | **Elegida** |

P3 separa el sistema en tres planos con tasas distintas:
- **Datos (HPS):** archivos y 192 KB/s de muestras.
- **Procesamiento (FPGA):** cada muestra con tiempo fijo.
- **Control (Nios V):** eventos esporádicos de botones, volumen y pantalla.

Cada plano queda en el elemento de procesamiento que mejor lo resuelve.

## Decisiones de co-diseño dentro de P3

Además de la partición y la comparación de filtros de [arquitectura.md](arquitectura.md#alternativas-para-el-filtro-dsp):

| Función | Alternativas | Métrica | Decisión y motivo |
|---|---|---|---|
| Frecuencia del codec | Reconfigurar el WM8731 por pista / fija a 48 kHz con conversión en el HPS | El WM8731 no ofrece 16 kHz; 44,1 kHz requiere otro MCLK; reconfigurar agrega silencio y estados | **Fija a 48 kHz**: un solo juego de coeficientes por filtro y base de tiempo fija; el reproductor completo, con la conversión, usa 0–2 % de CPU |
| Filtros | Software en el ARM / FIR paralelo / FIR secuencial / IP | Multiplicadores, ciclos por muestra | **FIR secuencial propio** con 2 multiplicadores: 138 de 1041 ciclos por muestra y 6 de 87 bloques DSP |
| Ubicación del filtro respecto a la FIFO | Antes de la FIFO / después | Latencia del cambio de filtro | **Después**: el cambio aplica a la siguiente muestra (≤ 2,7 ms con la FIFO del Audio Core); antes de la FIFO serían hasta 85 ms |
| Volumen | Escalar en el HPS / multiplicador en `audio_proc` | Latencia y saturación | **Hardware**: aplica a la siguiente muestra y comparte la saturación del FIR; con software el cambio esperaría a vaciar 85 ms de FIFO |
| Tiempo MM:SS | Temporizador del Nios V / contador de muestras en `audio_proc` | Exactitud y pausa | **Contador de muestras**: cuenta lo que realmente suena y la pausa lo congela sin software |
| Buffer HPS → FPGA | FIFO de 1024 / 4096 / mayor | M10K contra margen frente a Linux | **4096 (85 ms, 16 M10K)**: Linux 3.12 sin parches de tiempo real no garantiza el período del lazo de 2 ms; en 44 min no se vació |
| Comunicación HPS ↔ Nios V | IP Mailbox con interrupciones / registros PIO / RAM compartida | Complejidad y bloqueos | **RAM de 4 KB con un escritor por campo**: sin bloqueos ni interrupciones; el HPS consulta cada 2 ms |
| Pantalla externa | Monitor VGA / OLED I2C | M10K para el framebuffer | **OLED SSD1306**: framebuffer de 1 KB en la RAM del Nios V; un buffer VGA no cabe con el 72 % de M10K ya usado |
| Configuración de la FPGA al arrancar | Flash de configuración (AS) / U-Boot desde la SD | Que funcione en esta placa; tiempo | **U-Boot**: la flash de esta revisión no configura la FPGA; desde la SD se carga en 0,98 s y se actualiza copiando un archivo |
| Programa del Nios V al arrancar | Descarga por JTAG / RAM inicializada en el bitstream | Arranque sin PC | **RAM inicializada** con `ram.hex`; `memoria` la actualiza sin recompilar |

## Riesgos y decisiones que cambiaron

| Evento | Impacto | Respuesta | Resultado |
|---|---|---|---|
| El potenciómetro no estaba disponible al inicio | No se podía probar VOL-01 | Opción `-f` del reproductor (`MBX_FLAG_FIXED_VOL`) para trabajar con volumen 1,0 | Se integró al llegar el potenciómetro, sin cambiar el hardware |
| El equipo cambió el monitor VGA por una OLED I2C | Otra interfaz y otro controlador | PIO bidireccional de 2 bits e I2C por software en el Nios V | Ahorra el buffer de video; menos M10K |
| La flash de configuración no configura la FPGA | Sin arranque autónomo por la ruta prevista | Se movió la configuración a U-Boot con el `.rbf` en la SD | Arranque en 6,89 s |
| El HPS se congelaba al acceder al puente LW sin el diseño | Bloqueo total de la placa | El script de arranque espera `user mode` antes de habilitar el puente | Sin bloqueos en los arranques medidos |
| Violación de hold | Diseño no confiable | Optimización de hold en todas las esquinas | Hold +0,015 ns, setup +1,727 ns |
| Plazo de entrega | Integrar todo al final era riesgoso | Etapas incrementales, cada una probada en la placa | Cada etapa quedó funcional antes de seguir |

## Verificación en capas

| Nivel | Qué cubre | Herramienta | Resultado |
|---|---|---|---|
| Software en PC | `wav`, `catalog`, `resampler`, `mailbox`, `player`, `texto`, `ui` con `audio_proc` simulado | `make test` (gcc) | 87 verificaciones, 0 fallas |
| Hardware aislado | `audio_proc` contra un modelo bit-exacto de Python, con un Audio Core simulado con contrapresión | Icarus Verilog 12 y Questa 2025.2 | 90 verificaciones, 0 fallas ([audio_proc.md](verificacion/audio_proc.md)) |
| Etapas en la placa | Tono y filtros con el Nios V; WAV desde el HPS; OLED y arranque autónomo | Consolas UART y JTAG | Cada etapa aprobada antes de la siguiente |
| Sistema | Metas de rendimiento, estabilidad y memoria | Cronómetro, consolas, `top`, `/proc` | [sistema.md](verificacion/sistema.md) |

## Metas y resultados

| Meta | Objetivo | Resultado |
|---|---|---|
| Arranque | < 10 s | 6,89 s en promedio (3 mediciones) |
| Respuesta a botones | < 200 ms | Máximo 13,9 ms (20 mediciones) |
| Cambio de filtro | < 100 ms | Siguiente muestra + FIFO del Audio Core: ≤ 2,7 ms (por diseño) |
| Cambio de canción | < 2 s | Comando aplicado en ≤ 13,9 ms; 0,2 ms de silencio entre pistas |
| Estabilidad | Sin cortes ni reinicios | 44 min 10 s, 0 vacíos de FIFO dentro de una pista |
| Recursos | Caber en el 5CSEMA5 | 13 % ALMs, 72 % M10K, 7 % DSP ([recursos-potencia.md](recursos-potencia.md)) |
