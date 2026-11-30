# Requisitos y lista de cumplimiento

**Issue:** DOC-01 · **Fuentes:** especificación del Proyecto II (sección 3, *Especificación*, y sección 5, *Entregables*) e indicaciones del profesor · **Estado al:** 2026-11-29

Estado: ✔ cumple, ✖ no cumple, ◐ parcial o pendiente.

## Funcionalidades del reproductor

| ID | Requisito | Implementación | Estado | Evidencia |
|---|---|---|---|---|
| F-01 | Al menos 10 canciones en la SD | Catálogo de hasta 64 WAV en `/home/root/musica`; la demostración usa 12 | ✔ | [Validación](verificacion/sistema.md#reproducción-prolongada-qa-03): `12 pistas validas` |
| F-02 | WAV de 16 bits a 8, 16 y 44,1 kHz | `wav.c` valida el formato; `resampler.c` convierte a 48 kHz | ✔ | 12 pistas a las tres frecuencias en la placa; 19 + 9 verificaciones en `make test` |
| F-03 | Título, artista, álbum y duración total | `wav.c` lee `INAM`, `IART`, `IPRD`; duración = tramas de `data` / frecuencia de muestreo | ✔ | [Pantalla OLED](diseno-software.md#pantalla-oled-ui-02-ui-03-ui-04) |
| F-04 | Navegación anterior/siguiente con reproducción continua | `player.c`: `NEXT`/`PREV` circulares; si sonaba, la nueva pista suena | ✔ | [Latencia](verificacion/sistema.md#latencia-de-los-controles-ctl-02): 10 cambios con `FIFO vacia 0` |
| F-05 | Play, pausa, stop, anterior y siguiente | KEY1, KEY2, KEY3 y KEY0 | ✔ | [Botones](diseno-software.md#botones) |
| F-06 | Botones con respuesta por interrupciones | PIO con IRQ 2 y ISR en el Nios V | ✔ | [Botones](diseno-software.md#botones) |
| F-07 | Estado de reproducción visible | Icono y texto en la OLED; estado en la consola del HPS | ✔ | [Pantalla OLED](diseno-software.md#pantalla-oled-ui-02-ui-03-ui-04) |
| F-08 | Pasar a la siguiente canción al terminar | `player_poll` espera que la FIFO se vacíe y avanza; al terminar la última queda Detenido en la primera | ✔ | 12 pistas seguidas en [QA-03](verificacion/sistema.md#reproducción-prolongada-qa-03) |
| F-09 | Tiempo MM:SS en displays de 7 segmentos | `audio_proc` cuenta muestras y maneja HEX3..HEX0 | ✔ | [Verificación de `audio_proc`](verificacion/audio_proc.md) (BCD y acarreos) |
| F-10 | Metadatos en una pantalla externa | OLED SSD1306 de 128×64 por I2C, manejada por el Nios V | ✔ | [Partición](arquitectura.md#partición) |
| F-11 | Número de canción y total | `NN/NN` en la OLED; número de pista en HEX5..HEX4 | ✔ | [Pantalla OLED](diseno-software.md#pantalla-oled-ui-02-ui-03-ui-04) |
| F-12 | Indicación del filtro activo | Nombre del filtro en la OLED, leído de `STATUS` | ✔ | [Pantalla OLED](diseno-software.md#pantalla-oled-ui-02-ui-03-ui-04) |
| F-13 | Al menos 3 filtros que modifiquen audiblemente el sonido | Pasa-bajos 1 kHz, pasa-altos 2 kHz y pasa-banda 300–3400 Hz (FIR de 127 taps), más bypass | ✔ | [Respuesta de los filtros](img/filtros_respuesta.png), [espectros simulados](img/verificacion_filtros.png) |
| F-14 | Selección por switches en tiempo real | SW1..SW0 sincronizados en `audio_proc` | ✔ | Caso 7 de la [verificación](verificacion/audio_proc.md) |
| F-15 | Sin distorsión audible en bypass | Bypass sin filtrado; volumen ≤ 1,0 con saturación | ✔ | Caso 0 de la [verificación](verificacion/audio_proc.md): salida idéntica a la entrada |
| F-16 | Cambio de filtro en menos de 100 ms | El filtro se elige al sacar cada muestra de la FIFO: aplica a la siguiente muestra (21 µs) más la FIFO del Audio Core (2,7 ms) | ✔ | [Módulo propio](hardware-audio-proc.md#justificación-técnica) |
| R-01 | Operativo en menos de 10 s tras el reset | U-Boot configura la FPGA desde la SD y Linux lanza el reproductor | ✔ | [6,89 s en promedio](verificacion/sistema.md#tiempo-de-arranque-qa-02-arc-04) |
| R-02 | Respuesta a botones en menos de 200 ms | ISR → buzón → HPS cada 2 ms | ✔ | [Máximo 13,9 ms](verificacion/sistema.md#latencia-de-los-controles-ctl-02) |
| R-03 | Sin interrupciones ni reinicios | — | ✔ | [44 min 10 s sin reinicios](verificacion/sistema.md#reproducción-prolongada-qa-03) |
| R-04 | Transición entre canciones en menos de 2 s | La nueva pista empieza a llenar la FIFO en la misma iteración del comando | ✔ | Comando aplicado en ≤ 13,9 ms; 8 muestras (0,2 ms) de silencio entre pistas en la prueba de `player` |

## Hardware obligatorio

| ID | Requisito | Implementación | Estado | Evidencia |
|---|---|---|---|---|
| H-01 | Módulo propio con registros de control, estado y datos mapeado a memoria | `audio_proc`: 14 registros de 32 bits en `0xFF200000` | ✔ | [Módulo propio](hardware-audio-proc.md), [mapa de registros](mapa-registros.md) |
| H-02 | Verificación aislada del módulo y su filtro antes de integrar | Testbench con modelo del Audio Core y vectores bit-exactos, en Icarus y Questa | ✔ | [Verificación de `audio_proc`](verificacion/audio_proc.md): 90 verificaciones, 0 fallas |
| H-03 | Audio por la IP de audio en la FPGA, no por el HPS | Audio Core de University Program; `audio_proc` le escribe por su maestro Avalon-MM | ✔ | [Interfaz con el Audio Core](mapa-registros.md#interfaz-con-el-audio-core) |
| H-04 | Manejo directo de los 7 segmentos | Decodificador en `audio_proc` | ✔ | [Módulo propio](hardware-audio-proc.md) |
| H-05 | Ningún componente sin función justificada | Cada instancia tiene función en la partición | ✔ | [Partición](arquitectura.md#partición), [recursos por instancia](recursos-potencia.md#recursos-por-instancia) |

## Software obligatorio

| ID | Requisito | Implementación | Estado | Evidencia |
|---|---|---|---|---|
| S-01 | Acceso a la SD desde el HPS | Linux monta la SD; `catalog.c` y `player.c` leen los archivos | ✔ | [Módulos del HPS](diseno-software.md#módulos-del-hps) |
| S-02 | Interrupciones para los botones | ISR del PIO en el Nios V | ✔ | [Botones](diseno-software.md#botones) |
| S-03 | Parseo de metadatos (artista, álbum, duración) | `wav.c` | ✔ | [API](diseno-software.md#api-de-los-módulos) |
| S-04 | Interfaz de usuario que coordina el sistema | Nios V: botones, volumen, pantalla; HPS: máquina de estados | ✔ | [Diseño de software](diseno-software.md) |
| S-05 | Gestión eficiente de memoria | Buffers estáticos, presupuesto medido | ✔ | [Memoria y buffers](verificacion/sistema.md#memoria-buffers-y-procesador-qa-04) |
| S-06 | Nios V con punteros directos, sin `alt_*` ni `IOWR`/`IORD` | `hw.h`; única excepción autorizada: `alt_ic_isr_register` (P-01) | ✔ | [Restricciones del profesor](diseno-software.md#restricciones-del-profesor) |
| S-07 | SO del HPS mínimo, sin visualización ni interacción | Linux de consola sin servicios de red ni demostración; la aplicación arranca sola | ✔ | [Arranque autónomo](diseno-software.md#arranque-autónomo-arc-04-qa-02) |

## Co-diseño hardware/software

| ID | Requisito | Decisión | Estado | Evidencia |
|---|---|---|---|---|
| C-01 | 3 filtros; al menos uno en HDL propio, sin IP de filtrado | Los 3 en HDL propio: motor MAC secuencial con 4 bancos de coeficientes | ✔ | [Módulo propio](hardware-audio-proc.md), [alternativas](arquitectura.md#alternativas-para-el-filtro-dsp) |
| C-02 | Volumen con potenciómetro en el AD7928 (ADC Controller) | El Nios V lee CH0; multiplicador Q1.15 en `audio_proc` | ✔ | [Volumen](diseno-software.md#volumen-vol-01-vol-02) |
| C-03 | Control temporal | Contador de muestras en hardware | ✔ | [Módulo propio](hardware-audio-proc.md) |
| C-04 | Interfaz de visualización | Software en el Nios V con I2C por PIO | ✔ | [Pantalla OLED](diseno-software.md#pantalla-oled-ui-02-ui-03-ui-04) |
| C-05 | Control de reproducción | Máquina de estados en software (HPS) | ✔ | [Máquina de estados](diseno-software.md#máquina-de-estados-play-01) |

## Análisis de recursos y consumo

| ID | Requisito | Estado | Evidencia |
|---|---|---|---|
| A-01 | Recursos del sistema completo y del módulo propio por separado | ✔ | [Recursos](recursos-potencia.md) |
| A-02 | Potencia del sistema completo con el Power Analyzer | ✔ | [Potencia](recursos-potencia.md#potencia-estimada) |
| A-03 | Efecto de la partición en recursos y potencia | ✔ | [Análisis](recursos-potencia.md#análisis-de-la-partición) |

## Indicaciones del profesor

| ID | Indicación | Estado | Evidencia |
|---|---|---|---|
| P-01 | En el Nios V se permite el HAL solo para registrar interrupciones | ✔ | [Restricciones del profesor](diseno-software.md#restricciones-del-profesor) |
| P-02 | Extras (ecualizador, audio por UART/Bluetooth) solo con el monto acordado antes de iniciar | ◐ No iniciados | Issues EXTRA-01 y EXTRA-02 |

## Entregables

| ID | Entregable | Estado | Documento |
|---|---|---|---|
| D-01 | Diseño de software con requisitos y lista de chequeo | ✔ | [diseno-software.md](diseno-software.md), este documento |
| D-02 | Metodología de diseño | ✔ | [metodologia.md](metodologia.md) |
| D-03 | Diseño del hardware personalizado | ✔ | [hardware-audio-proc.md](hardware-audio-proc.md) |
| D-04 | Análisis de recursos y consumo | ✔ | [recursos-potencia.md](recursos-potencia.md) |
| D-05 | Herramientas de ingeniería | ✔ | [herramientas.md](herramientas.md) |
| D-06 | Flujo Git (Conventional Commits, ramas, issues) | ✔ | [CONTRIBUTING.md](CONTRIBUTING.md), issues y PR del repositorio |
| D-07 | README con instalación, compilación, uso, diagramas, interfaz del módulo, mapas de memoria, evidencia de filtros, resultados, capturas y videos | ◐ Falta enlazar el video de la demostración | [README.md](../README.md) |
