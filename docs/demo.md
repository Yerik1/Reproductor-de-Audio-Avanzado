# Demostración y checklist de entrega

**Issue:** DEMO-01 · Requisitos que cubre cada paso: [requisitos.md](requisitos.md)

## Preparación

| ✔ | Elemento |
|---|---|
| ☐ | microSD preparada con `tools/preparar_sd.sh` y la compilación final (`reproductor.rbf` y `reproductor`) |
| ☐ | 12 canciones: pistas 1–8 a 44,1 kHz, 9–10 a 16 kHz y 11–12 a 8 kHz |
| ☐ | SW10 en MSEL = `01010` (1 ON, 2 OFF, 3 ON, 4 OFF, 5 ON) |
| ☐ | Pantalla OLED en GPIO 0: pines 1 SDA, 2 SCL, 29 3,3 V, 30 GND |
| ☐ | Potenciómetro en el header ADC: pines 1 VCC5, 2 ADC_IN0, 10 GND |
| ☐ | Amplificador PAM y parlante en LINE OUT |
| ☐ | SW1..SW0 en `00` (bypass) y potenciómetro a volumen medio |
| ☐ | PC con PuTTY (COM3, 115 200) y la VM con `juart-terminal`, para mostrar las consolas |
| ☐ | Repositorio actualizado en `main` y documentación abierta |

## Guion

| # | Paso | Qué mostrar | Requisitos |
|---|---|---|---|
| 1 | Encender la placa sin la PC y cronometrar | "Iniciando el HPS..." y la pista `01/12` en unos 7 s; nadie toca el sistema operativo | R-01, S-07 |
| 2 | Recorrer la pantalla | Estado, `NN/NN`, título, artista, álbum, tiempo / duración, frecuencia, filtro y volumen | F-03, F-07, F-10, F-11, F-12 |
| 3 | KEY1, KEY1, KEY1 | Reproducir, pausa (tiempo congelado en HEX3..HEX0) y continuar | F-05, F-09 |
| 4 | KEY0 y KEY3 | Siguiente y anterior sonando: cambio inmediato y pista en HEX5..HEX4 | F-04, R-02, R-04 |
| 5 | KEY2 | Stop: Detenido, tiempo `00:00` | F-05 |
| 6 | SW1..SW0: `00` → `01` → `10` → `11` → `00` | Cambio audible e inmediato; nombre del filtro en la OLED | F-13, F-14, F-16 |
| 7 | Girar el potenciómetro | Volumen continuo, sin recorte; porcentaje en la OLED | C-02 |
| 8 | Ir a la pista 10 (16 kHz, 32 s) y dejarla terminar | Paso automático a la pista 11 (8 kHz) | F-02, F-08 |
| 9 | Consolas | HPS: línea `[audio]` con `escrituras descartadas 0`; Nios V: latencia de los botones | R-02, S-05 |
| 10 | Verificación aislada | `bash fpga/sim/audio_proc/run_iverilog.sh` → `RESULTADO: PASS`; diagramas de tiempo | H-01, H-02 |
| 11 | Documentación | Metodología, recursos y potencia, validación, README | D-01 a D-07 |
| 12 | Flujo Git | Issues, ramas, PR con plantilla y commits convencionales | D-06 |

## Contingencias

| Síntoma | Acción |
|---|---|
| La placa no pasa de U-Boot o la OLED queda en "Iniciando el HPS..." | Revisar MSEL `01010` y que la partición FAT tenga `reproductor.rbf`; la consola serie indica el motivo |
| OLED en negro | Revisar pines 1, 2, 29 y 30 del GPIO 0; el sistema sigue funcionando y reintenta la pantalla cada 2 s |
| Sin sonido | Revisar el cable en LINE OUT, la alimentación del PAM y el potenciómetro |
| "HPS sin respuesta" en la OLED | En la consola serie: `/etc/init.d/reproductor restart` |
| Hay que cargar el diseño por JTAG | `/etc/init.d/reproductor stop`, `bash fpga/scripts/build_fpga.sh programar`, `/etc/init.d/reproductor start` |

## Checklist obligatorio

| ✔ | Verificación |
|---|---|
| ☐ | Ensayo completo del guion con la placa sin la PC, en el orden de la tabla |
| ☐ | Los 12 pasos funcionan sin reiniciar la placa |
| ☐ | Cada integrante sabe explicar la partición HW/SW, `audio_proc` y su verificación, el software de ambos procesadores y los resultados |
| ☐ | `main` contiene la versión demostrada y todos los PR están revisados por otro integrante |
| ☐ | README y `docs/` revisados: enlaces, imágenes y tablas |
| ☐ | Issues cerrados o con su estado actualizado |

## Firmas del equipo

| Integrante | Parte que presenta | Firma | Fecha |
|---|---|---|---|
| Yerik | | | |
| Emmanuel | | | |
| Gabriel | | | |
| Sergio | | | |
