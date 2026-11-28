#ifndef UI_H
#define UI_H

/* Composicion de la pantalla OLED de 128x64 (8 paginas de 8 filas, 21 caracteres por linea).
 * No accede al hardware: dibuja en un framebuffer con el formato de memoria del SSD1306. */
#include <stdint.h>

#define UI_COLS   21
#define UI_PAGES  8
#define UI_WIDTH  128

enum { UI_HPS_ESPERA = 0, UI_HPS_LISTO = 1, UI_HPS_PERDIDO = 2 };

typedef struct {
    int         hps;          /* UI_HPS_* */
    uint32_t    espera_ds;    /* decimas de segundo desde la configuracion de la FPGA */
    uint32_t    state;        /* MBX_ST_* */
    uint32_t    track;        /* 0 .. total-1 */
    uint32_t    total;
    uint32_t    elapsed_s;
    uint32_t    duration_s;
    uint32_t    sample_rate;
    uint32_t    filter;       /* 0..3 */
    int         volume_pct;   /* -1 = volumen fijo */
    const char *title;
    const char *artist;
    const char *album;
    uint32_t    scroll;       /* pasos de desplazamiento de los textos largos */
} ui_view_t;

void ui_render(uint8_t fb[UI_PAGES][UI_WIDTH], const ui_view_t *v);

/* Desplazamiento (en caracteres) de un texto de len caracteres en el paso step. */
uint32_t ui_scroll_offset(uint32_t len, uint32_t step);

#endif
