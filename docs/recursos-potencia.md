# Análisis de recursos y consumo

**Issues:** DOC-04, DOC-05 · **Compilación:** Quartus Prime 25.1std.0 Build 1129 Lite Edition, dispositivo 5CSEMA5F31C6, fitter del 27 nov 2026 (el mismo `reproductor.rbf` de la validación en la placa) · **Potencia:** Power Analyzer de Quartus sobre esa compilación, 29 nov 2026

## Método

Las tablas de este documento se generan de los reportes de Quartus, sin copiarlas a mano:

```bash
bash fpga/scripts/build_fpga.sh compilar        # sistema completo (ya incluye audio_proc)
bash fpga/scripts/build_fpga.sh potencia        # Power Analyzer sobre la compilación anterior
python3 tools/reporte_fpga.py fpga/quartus/output_files
```

- **Sistema completo:** `reproductor.fit.summary`.
- **Por instancia:** tabla *Fitter Resource Utilization by Entity* de `reproductor.fit.rpt`. Da los recursos de `audio_proc` por separado, con la misma compilación y las mismas unidades que el sistema, así que las dos mediciones son comparables.
- **Potencia por instancia:** tabla *Thermal Power Dissipation by Hierarchy* de `reproductor.pow.rpt`.

## Utilización de recursos

### Sistema completo

| Recurso | Uso |
|---|---|
| Logic utilization (in ALMs) | 4,212 / 32,070 ( 13 % ) |
| Total registers | 5650 |
| Total pins | 200 / 457 ( 44 % ) |
| Total block memory bits | 2,292,736 / 4,065,280 ( 56 % ) |
| Total RAM Blocks | 286 / 397 ( 72 % ) |
| Total DSP Blocks | 6 / 87 ( 7 % ) |
| Total PLLs | 1 / 6 ( 17 % ) |
| Total DLLs | 1 / 4 ( 25 % ) |

### Recursos por instancia

`ALMs` es *ALMs needed* del fitter y `Registros` son los registros lógicos dedicados. Cada valor incluye las subinstancias. El resumen anterior cuenta 5650 registros porque suma 226 registros de E/S.

| Instancia | ALMs | ALUTs | Registros | Bits de memoria | M10K | DSP |
|---|---|---|---|---|---|---|
| **Sistema completo** (`reproductor_top`) | 4212.0 | 6572 | 5424 | 2292736 | 286 | 6 |
| `jtag_uart` (altera_avalon_jtag_uart) | 58.3 | 116 | 111 | 1024 | 2 | 0 |
| `rst_controller` (altera_reset_controller) | 3.0 | 7 | 17 | 0 | 0 | 0 |
| `rst_controller_001` (altera_reset_controller) | 0.5 | 2 | 3 | 0 | 0 | 0 |
| `rst_controller_002` (altera_reset_controller) | 0.7 | 1 | 3 | 0 | 0 | 0 |
| **`audio_proc_0` (audio_proc)** | 511.8 | 913 | 672 | 143360 | 18 | 6 |
| `adc` (reproductor_soc_adc) | 138.3 | 249 | 283 | 0 | 0 | 0 |
| `audio` (reproductor_soc_audio) | 170.3 | 316 | 286 | 16384 | 4 | 0 |
| `audio_pll` (reproductor_soc_audio_pll) | 0.0 | 0 | 0 | 0 | 0 | 0 |
| `av_config` (reproductor_soc_av_config) | 116.7 | 180 | 174 | 0 | 0 | 0 |
| `cpu` (reproductor_soc_cpu) | 1842.4 | 2510 | 2485 | 2048 | 2 | 0 |
| `hps_0` (reproductor_soc_hps_0) | 0.0 | 0 | 0 | 0 | 0 | 0 |
| `key_pio` (reproductor_soc_key_pio) | 12.4 | 16 | 21 | 0 | 0 | 0 |
| `mailbox` (reproductor_soc_mailbox) | 0.0 | 0 | 0 | 32768 | 4 | 0 |
| `mm_interconnect_0` (reproductor_soc_mm_interconnect_0) | 1134.3 | 1967 | 1246 | 0 | 0 | 0 |
| `oled_pio` (reproductor_soc_oled_pio) | 3.3 | 4 | 6 | 0 | 0 | 0 |
| `ram` (reproductor_soc_ram) | 137.0 | 149 | 6 | 2097152 | 256 | 0 |

El sistema completo también incluye el concentrador de depuración JTAG (`sld_hub`), que no aparece en la lista porque está fuera de `reproductor_soc`.

### Módulo propio `audio_proc`

| Bloque | ALMs | ALUTs | Registros | Bits de memoria | M10K | DSP |
|---|---|---|---|---|---|---|
| **`audio_proc` completo** | 511.8 | 913 | 672 | 143360 | 18 | 6 |
| `u_fifo` (audio_proc_fifo) | 27.5 | 49 | 27 | 131072 | 16 | 0 |
| `u_fir` (audio_proc_fir) | 204.5 | 376 | 211 | 12288 | 2 | 6 |
| `Div0` (lpm_divide) | 18.0 | 36 | 0 | 0 | 0 | 0 |
| `Mod0` (lpm_divide) | 19.8 | 40 | 0 | 0 | 0 | 0 |

`Div0` y `Mod0` son el divisor por 10 que separa decenas y unidades del número de pista para HEX5..HEX4.

### Comparación sistema / módulo propio

| Recurso | Sistema completo | `audio_proc` | Fracción |
|---|---|---|---|
| ALMs | 4 212 | 511.8 | 12.2 % |
| ALUTs | 6 572 | 913 | 13.9 % |
| Registros | 5 424 | 672 | 12.4 % |
| Bits de memoria | 2 292 736 | 143 360 | 6.3 % |
| M10K | 286 | 18 | 6.3 % |
| DSP | 6 | 6 | 100.0 % |

### Tiempos

| Análisis | Holgura mínima (ns) | Esquina | Reloj |
|---|---|---|---|
| Setup | 1.727 | Slow 1100mV 0C | `afi_clk_write_clk` |
| Hold | 0.015 | Slow 1100mV 85C | `CLOCK_50` |
| Recovery | 3.375 | Slow 1100mV 85C | `afi_clk_write_clk` |
| Removal | 0.328 | Fast 1100mV 0C | `CLOCK_50` |
| Minimum Pulse Width | 0.608 | Slow 1100mV 85C | `pll_write_clk_dq_write_clk` |

Todas las holguras son positivas: el diseño cumple tiempos en las cuatro esquinas del modelo.

## Potencia estimada

| Concepto | Valor |
|---|---|
| Total Thermal Power Dissipation | 718.91 mW |
| Core Dynamic Thermal Power Dissipation | 228.03 mW |
| Core Static Thermal Power Dissipation | 419.59 mW |
| I/O Thermal Power Dissipation | 71.29 mW |
| Power Estimation Confidence | Low: user provided insufficient toggle rate data |

| Supuesto | Valor |
|---|---|
| Default Power Toggle Rate | 12.5% |
| Default Power Input I/O Toggle Rate | 12.5% |
| Use vectorless estimation | On |
| Use Input Files | Off |
| Device Power Characteristics | TYPICAL |
| Ambient Temperature | 25 |
| Preset Cooling Solution | 23 MM HEAT SINK WITH 200 LFPM AIRFLOW |
| Board thermal model | None (CONSERVATIVE) |
| Enable HPS | Off |

### Supuestos

- **Estimación sin vectores:** no se usó un VCD de simulación. Todas las señales sin actividad conocida conmutan al 12,5 % por ciclo, el valor por defecto. Por eso Quartus califica la confianza como *Low*. El resultado es un orden de magnitud para comparar bloques, no una medición.
- **Condiciones de operación:**
  - Ambiente: 25 °C, con la solución térmica predeterminada (disipador de 23 mm con 200 LFPM).
  - Unión: 28,2 °C, calculada por Quartus.
  - Características del dispositivo: típicas.
- **Sin el HPS:** `Enable HPS` está desactivado, así que no se incluyen los núcleos ARM ni su caché. La fila `hps_0` es la interfaz de E/S de la DDR3 del HPS:

  | Bloque de la interfaz DDR3 | Potencia |
  |---|---|
  | Retardos DQS | 60,48 mW |
  | E/S DDR | 34,31 mW |
  | FIFO de lectura | 25,60 mW |
  | DLL | 10,48 mW |

| Instancia | Total | Dinámica de bloques | Dinámica de ruteo |
|---|---|---|---|
| **Sistema completo** (`reproductor_top`) | 289.33 mW | 251.34 mW | 35.19 mW |
| `adc` (reproductor_soc_adc) | 0.73 mW | 0.52 mW | 0.21 mW |
| `audio` (reproductor_soc_audio) | 2.53 mW | 2.02 mW | 0.51 mW |
| `audio_pll` (reproductor_soc_audio_pll) | 17.43 mW | 17.36 mW | 0.07 mW |
| **`audio_proc_0` (audio_proc)** | 11.82 mW | 9.45 mW | 2.37 mW |
| `av_config` (reproductor_soc_av_config) | 0.81 mW | 0.51 mW | 0.30 mW |
| `cpu` (reproductor_soc_cpu) | 13.95 mW | 7.02 mW | 6.93 mW |
| `hps_0` (reproductor_soc_hps_0) | 130.88 mW | 130.88 mW | 0.00 mW |
| `jtag_uart` (altera_avalon_jtag_uart) | 0.58 mW | 0.33 mW | 0.25 mW |
| `key_pio` (reproductor_soc_key_pio) | 0.04 mW | 0.03 mW | 0.01 mW |
| `mailbox` (reproductor_soc_mailbox) | 0.50 mW | 0.47 mW | 0.03 mW |
| `mm_interconnect_0` (reproductor_soc_mm_interconnect_0) | 12.70 mW | 4.23 mW | 8.47 mW |
| `oled_pio` (reproductor_soc_oled_pio) | 0.04 mW | 0.01 mW | 0.03 mW |
| `ram` (reproductor_soc_ram) | 54.86 mW | 54.11 mW | 0.75 mW |
| `rst_controller` (altera_reset_controller) | 0.42 mW | 0.01 mW | 0.41 mW |
| `rst_controller_001` (altera_reset_controller) | 0.01 mW | 0.00 mW | 0.00 mW |
| `rst_controller_002` (altera_reset_controller) | 0.01 mW | 0.01 mW | 0.00 mW |

En la tabla por instancia, el total incluye la potencia dinámica de bloques y de ruteo de cada instancia, más 2,80 mW de potencia estática de E/S. La potencia estática del núcleo (419,59 mW) es del dispositivo y no se reparte por instancia.

## Análisis de la partición

| Decisión de partición | Efecto medido en recursos y potencia |
|---|---|
| Los tres filtros, el volumen, la FIFO, el tiempo y los 7 segmentos en `audio_proc` | **Costo en la FPGA:** 511,8 ALMs (12,2 % del sistema), 18 M10K (6,3 %), los 6 bloques DSP del diseño (7 % de los 87 del dispositivo) y 11,82 mW (5,2 % de la potencia dinámica del núcleo). **En software:** el mismo trabajo cuesta 0 recursos de la FPGA, pero son 12,3 M MAC/s en el ARM, y el cambio de filtro esperaría a vaciar la FIFO (hasta 85 ms en lugar de 2,7 ms). **Requisito:** el enunciado exige al menos un filtro en HDL |
| FIR secuencial en lugar de paralelo | **Secuencial:** 2 multiplicadores para el FIR y 138 ciclos por muestra ([diagrama de tiempo](hardware-audio-proc.md#diagramas-de-tiempo)). **Paralelo:** necesitaría ≥ 254 multiplicadores, con 87 bloques DSP en el dispositivo. **Costo de secuencializar:** el motor de control (`u_fir`: 204,5 ALMs) y los bloques de RAM |
| Plano de control en un Nios V/m bare metal | **Costo:** es el bloque más costoso. El procesador ocupa 1842,4 ALMs (44 % del sistema) y su RAM de 256 KB ocupa 256 de los 286 M10K. Es la mayor potencia dinámica después de la interfaz DDR3: 54,86 mW la RAM y 13,95 mW el procesador. **Beneficio:** botones por interrupción sin controladores de Linux y arranque del control apenas se configura la FPGA. **Optimización posible:** el programa ocupa 117 656 B (45 %), así que reducir la RAM a 128 KB liberaría 128 M10K |
| Dos procesadores comparten `audio_proc` y el buzón | **Costo:** el interconector suma 1134,3 ALMs (27 %) y 12,70 mW, porque tres maestros (Nios V, puente LW del HPS y `audio_proc.m0`) llegan a esclavos compartidos |
| Pantalla OLED I2C en lugar de VGA | **OLED:** 3,3 ALMs y 0,04 mW (`oled_pio`), y el framebuffer de 1 KB vive en la RAM existente. **VGA:** solo un framebuffer de 320 × 240 a 8 bits ocuparía 75 de los 111 M10K libres, más el controlador de video |
| Codec fijo a 48 kHz, conversión en el HPS | **Hardware:** un solo PLL de audio (17,43 mW) y un solo juego de coeficientes por filtro (2 M10K). **Costo:** la conversión se ejecuta en el ARM, que usa 0–2 % de CPU (`top`, en [sistema.md](verificacion/sistema.md)) |
| Buzón en RAM de 4 KB en lugar de un periférico con interrupciones | 4 M10K y 0,50 mW, sin lógica de control |

**Conclusión:**
- **Lógica:** queda holgura de sobra, con 13 % de ALMs y 7 % de DSP.
- **Recurso escaso:** la memoria embebida (72 %). La mayor parte la ocupa la RAM del Nios V, no el hardware propio.
- **Potencia del diseño:** la decide la memoria (RAM del Nios V y la interfaz DDR3), no el procesamiento de audio.
