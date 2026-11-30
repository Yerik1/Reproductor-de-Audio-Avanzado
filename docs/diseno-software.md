# Diseño de software

**Issue:** DOC-01 (base), UI-02, UI-03, UI-04, ARC-04 · Contrato de hardware: [mapa-registros.md](mapa-registros.md) · Arquitectura: [arquitectura.md](arquitectura.md)

## Programas

| Programa | Procesador | Fuente | Función |
|---|---|---|---|
| `reproductor` | HPS, Linux, binario estático | `sw/src/main_hps.c` | Catálogo de la SD, máquina de estados, lectura de WAV, conversión a 48 kHz y envío de muestras a `audio_proc` |
| `control` | Nios V/m, bare metal, embebido en el bitstream | `sw/niosv/control/` | ISR de botones, comandos al HPS, volumen desde el ADC, pantalla OLED, consola y medición de latencia |
| `bringup` | Nios V/m, bare metal | `sw/niosv/bringup/main.c` | Prueba de la etapa 1 sin HPS |

## Módulos del HPS

| Módulo | Responsabilidad | Pruebas |
|---|---|---|
| `wav` | Valida RIFF/WAVE PCM de 16 bits (1–2 canales, 8–48 kHz) y extrae `INAM`, `IART`, `IPRD` | 19 verificaciones: formatos válidos, inválidos, truncados, metadatos antes y después de `data` |
| `catalog` | Lista ordenada por nombre de archivo, omite ocultos y rechaza WAV inválidos sin detenerse; valores por defecto sin metadatos | 11 verificaciones |
| `resampler` | Interpolación lineal con posición Q32.32 hacia 48 kHz, por bloques | 9 verificaciones: identidad, monotonía, 44,1 kHz, equivalencia por bloques, mono |
| `mailbox` | Cola de comandos y estado con contador de secuencia | 5 verificaciones: cola llena, orden, lectura consistente |
| `player` | Máquina de estados y alimentación de la FIFO a través de `audio_out_t` | 21 verificaciones con `audio_proc` simulado: lista completa bit-exacta, pausa, siguiente, stop, navegación circular |
| `texto` | Convierte título, artista y álbum (UTF-8 o Latin-1) a ASCII antes de publicarlos en el buzón, porque la fuente de la pantalla solo tiene ASCII | 8 verificaciones: acentos, ñ, comillas y guiones tipográficos, emoji, controles, truncado |

`player` no accede al hardware directamente: recibe una interfaz `audio_out_t` (espacio en la FIFO, FIFO vacía, escribir, `CTRL`, `TRACK`). En la placa la implementa `main_hps.c` con punteros a la ventana del puente LW obtenida con `mmap` de `/dev/mem`; en las pruebas, un modelo que consume 48 muestras por milisegundo.

## Máquina de estados (PLAY-01)

```mermaid
stateDiagram-v2
    [*] --> Detenido
    Detenido --> Reproduciendo: reproducir/pausa
    Reproduciendo --> Pausado: reproducir/pausa
    Pausado --> Reproduciendo: reproducir/pausa
    Reproduciendo --> Detenido: stop
    Pausado --> Detenido: stop
    Reproduciendo --> Reproduciendo: siguiente / anterior / fin de pista
    Reproduciendo --> Detenido: fin de la última pista
```

| Evento | Efecto | Motivo |
|---|---|---|
| Pausa | `RUN = 0`; la FIFO conserva las muestras | Reanuda sin perder audio y el tiempo en HEX se congela solo |
| Stop | `FLUSH`, `TIME_CLR`; queda en la misma pista | Tiempo en 00:00 y siguiente play desde el inicio |
| Siguiente / anterior | Circulares; si reproducía, la nueva pista suena; si no, queda detenido en ella | Navegación sin bordes muertos |
| Fin de pista | Espera la FIFO vacía, luego `FLUSH`, `TIME_CLR`, `TRACK` y precarga de la siguiente | El tiempo y la pista cambian cuando realmente cambia el audio; en la simulación el silencio entre pistas es de 0,2 ms |
| Fin de la lista | Detenido en la primera pista | Comportamiento definido (AUD-04) |

## Buzón HPS ↔ Nios V

Memoria de 4 KB en la FPGA (`0xFF210000`), accedida por ambos procesadores con punteros `volatile`.

| Campo | Escribe | Uso |
|---|---|---|
| `magic` | HPS | `MBX1` cuando el reproductor está listo |
| `heartbeat` | HPS | Se incrementa cada 2 ms; el Nios V detecta un HPS detenido |
| `flags` | HPS | `MBX_FLAG_FIXED_VOL` (opción `-f`): volumen fijo mientras no hay potenciómetro |
| `cmd_head`, `cmd[16]` | Nios V | Cola de comandos: un solo productor |
| `cmd_tail` | HPS | Comandos consumidos: un solo consumidor |
| `seq`, estado | HPS | Impar mientras se escribe; el Nios V descarta lecturas con `seq` impar o cambiado |

Cada lado escribe solo sus campos, así que no se necesitan bloqueos entre procesadores.

## Botones

| Botón | Comando |
|---|---|
| KEY3 | Anterior |
| KEY2 | Stop |
| KEY1 | Reproducir / pausa |
| KEY0 | Siguiente |

La ISR del Nios V lee y limpia el registro de edge capture del PIO, cuenta el evento y guarda `mtime`. El lazo principal envía el comando y, cuando el HPS lo consume, imprime la latencia (CTL-02). Los botones de la DE1-SoC tienen antirrebote por Schmitt trigger en la placa.

## Pantalla OLED (UI-02, UI-03, UI-04)

Módulos del Nios V en `sw/niosv/control/`:

| Módulo | Responsabilidad |
|---|---|
| `oled` | I2C por software sobre `oled_pio` (SCL de unos 160 kHz), detección en 0x3C o 0x3D, inicialización del SSD1306 y envío de una página de 128 bytes |
| `ui` | Composición de la pantalla en un framebuffer de 8 × 128 bytes, sin acceso al hardware; se prueba en PC (14 verificaciones) |
| `fuente` | Fuente de 5 × 7 píxeles para ASCII 0x20–0x7E y los iconos reproducir, pausa y stop |
| `consola` | Salida por la JTAG UART escrita en sus registros; descarta la salida si no hay un host leyendo, para no bloquear el lazo al arrancar sin la PC |

| Línea | Contenido |
|---|---|
| 0 (invertida) | Icono y estado (Detenido, Reproduciendo, Pausado) y pista `NN/NN` |
| 1–3 | Título, artista y álbum; si no caben en 21 caracteres se desplazan un carácter cada 300 ms |
| 4 | Tiempo transcurrido / duración y frecuencia del WAV |
| 5 | Barra de progreso |
| 6 | `Filtro:` y volumen en % de la posición del potenciómetro (o `Vol fijo`) |
| 7 | Nombre del filtro activo, leído de `audio_proc` (coincide con SW1..SW0) |

El tiempo sale del registro `TIME` de `audio_proc`, el mismo que muestran HEX3..HEX0. La pantalla se recompone cada 40 ms y solo se envían las páginas que cambiaron, una por vuelta del lazo (unos 7 ms), para que la atención de los botones no espere a la pantalla. Si la pantalla no responde, el sistema sigue funcionando y se reintenta la detección cada 2 s.

## Arranque autónomo (ARC-04, QA-02)

| Paso | Qué ocurre |
|---|---|
| 1 | El preloader y U-Boot arrancan desde la SD; `u-boot.scr` deja la espera de autoarranque en 0 s, carga `reproductor.rbf` desde la partición FAT y configura la FPGA (MSEL = 01010, FPP x32 con bitstream comprimido) |
| 2 | El Nios V arranca desde su RAM inicializada y muestra "Iniciando el HPS..." con el tiempo transcurrido; U-Boot arranca el kernel con `quiet` |
| 3 | Linux arranca sin los servicios de red, SSH, servidor web ni la demostración de Terasic (se movieron a `/etc/rc-desactivados`) |
| 4 | `/etc/init.d/reproductor` lanza `/home/root/iniciar.sh`, que espera a que la FPGA esté en `user mode`, habilita el puente LW y ejecuta el reproductor; si termina con error lo vuelve a lanzar |
| 5 | El reproductor imprime el tiempo desde el inicio del kernel y el Nios V imprime el tiempo desde la configuración de la FPGA; la pantalla pasa a la pista 1 |

Mediciones en la placa (consola serie, cuatro arranques; el primero además guarda el entorno de U-Boot una sola vez):

| Medición | Arranque 1 | Arranque 2 | Arranque 3 | Arranque 4 |
|---|---|---|---|---|
| U-Boot: lectura de `reproductor.rbf` (2 903 972 B) | 0,982 s | 0,981 s | 0,982 s | 0,981 s |
| U-Boot: lectura de `zImage` (3 809 104 B) | 1,284 s | 1,284 s | 1,284 s | 1,284 s |
| Inicio del kernel → reproductor listo (`/proc/uptime`) | 2,25 s | 2,30 s | 2,27 s | 2,26 s |

Desde el inicio del kernel el reproductor queda listo en 2,3 s, con una variación de 0,05 s entre arranques; las lecturas de U-Boot suman 2,3 s.

Desde el encendido hasta la pista `01/12` en la OLED la placa tarda 6,80–7,00 s (3 mediciones con cronómetro, promedio 6,89 s). El método, los 8 arranques del registro y las demás pruebas en la placa están en [`verificacion/sistema.md`](verificacion/sistema.md).

## Volumen (VOL-01, VOL-02)

| Elemento | Valor |
|---|---|
| Conexión | Potenciómetro entre VCC5 (pin 1 del header 2x5) y GND (pin 10); cursor en ADC_IN0 (pin 2) |
| Lectura | Canal CH0 del ADC Controller (`0xFF204000`) en auto-actualización, 12 bits, 0–5 V |
| Calibración medida en la placa | 0 en un extremo y 4095 en el otro: se usa el rango completo sin corrección |
| Ganancia | `VOLUME = v² / 512` en Q1.15: 0 → silencio, 4095 → `0x7FF0` (0,9995) |
| Volumen fijo | Con `reproductor -f` el HPS activa `MBX_FLAG_FIXED_VOL` y el Nios V escribe `0x8000` |

La curva cuadrática da más resolución en volúmenes bajos, donde el oído distingue cambios pequeños. La ganancia nunca supera 1 y `audio_proc` satura el producto, así que el volumen no introduce recorte.

## Memoria utilizada (AUD-02)

| Recurso | Tamaño | Uso |
|---|---|---|
| FIFO de `audio_proc` | 4096 × 32 bits (16 KB, M10K) | 85 ms de audio a 48 kHz entre escrituras del HPS |
| Buzón | 4 KB en la FPGA, 304 B usados (`mailbox_t`) | Comandos y estado HPS ↔ Nios V |
| RAM del Nios V | 256 KB en la FPGA | Programa `control`, framebuffer de la pantalla (2 × 1 KB) y pila |
| Memoria de bloques total (reporte de Quartus) | 2 292 736 bits (56 %), 286 de 397 bloques M10K (72 %) | Incluye las tres anteriores y los coeficientes FIR |
| `reproductor` (`arm-linux-gnueabihf-size`) | 384 KB de código, 13 KB de datos, 69 KB de `bss` | Binario estático, sin dependencias de la imagen |
| `catalog_t` | 30 472 B | Hasta 64 pistas con ruta y metadatos |
| `player_t` | 28 808 B | Bloque de lectura de 1024 tramas y salida remuestreada |

## Restricciones del profesor

- HAL solo para interrupciones: `alt_ic_isr_register` en el Nios V; ningún otro `alt_*`. La consola y la pantalla escriben directamente en los registros de la JTAG UART y del PIO.
- Acceso a periféricos con punteros a las bases de `system.h`, sin `IOWR`/`IORD`.
