#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "fuente.h"
#include "mailbox.h"

#define CELDA      6u
#define PAUSA      6u    /* pasos quietos antes de desplazar un texto largo */
#define SEPARACION 4u    /* espacios entre el final y el reinicio del texto */

static const char *const filter_name[4] = {
    "Bypass", "Pasa-bajos 1 kHz", "Pasa-altos 2 kHz", "Pasa-banda 300-3400Hz"
};

static const uint8_t *glyph(char c)
{
    unsigned char u = (unsigned char)c;

    if (u >= ICONO_PLAY && u <= ICONO_STOP)
        return fuente_iconos[u - ICONO_PLAY];
    if (u < 0x20u || u > 0x7Eu)
        u = '?';
    return fuente_ascii[u - 0x20u];
}

static void put_char(uint8_t *page, uint32_t col, char c)
{
    const uint8_t *g = glyph(c);
    uint32_t x = col * CELDA, i;

    if (col >= UI_COLS)
        return;
    for (i = 0; i < FUENTE_ANCHO; i++)
        page[x + i] = g[i];
    page[x + FUENTE_ANCHO] = 0;
}

static void put_text(uint8_t *page, uint32_t col, const char *s)
{
    while (*s && col < UI_COLS)
        put_char(page, col++, *s++);
}

static void put_right(uint8_t *page, const char *s)
{
    uint32_t n = (uint32_t)strlen(s);

    put_text(page, n < UI_COLS ? UI_COLS - n : 0u, s);
}

static void put_center(uint8_t *page, const char *s)
{
    uint32_t n = (uint32_t)strlen(s);

    put_text(page, n < UI_COLS ? (UI_COLS - n) / 2u : 0u, s);
}

uint32_t ui_scroll_offset(uint32_t len, uint32_t step)
{
    uint32_t cycle, p;

    if (len <= UI_COLS)
        return 0;
    cycle = len + SEPARACION;
    p = step % (cycle + PAUSA);
    return p < PAUSA ? 0u : p - PAUSA;
}

static void put_scroll(uint8_t *page, const char *s, uint32_t step)
{
    uint32_t len = (uint32_t)strlen(s);
    uint32_t off = ui_scroll_offset(len, step);
    uint32_t i, idx;

    if (len <= UI_COLS) {
        put_text(page, 0, s);
        return;
    }
    for (i = 0; i < UI_COLS; i++) {
        idx = (off + i) % (len + SEPARACION);
        put_char(page, i, idx < len ? s[idx] : ' ');
    }
}

static void invert(uint8_t *page)
{
    uint32_t x;

    for (x = 0; x < UI_WIDTH; x++)
        page[x] = (uint8_t)~page[x];
}

static void progress(uint8_t *page, uint32_t elapsed, uint32_t total)
{
    uint32_t fill = 0, x;

    if (total > 0)
        fill = (elapsed >= total ? 126u : (elapsed * 126u) / total);
    page[0] = page[UI_WIDTH - 1] = 0x3E;
    for (x = 1; x < UI_WIDTH - 1; x++)
        page[x] = (x <= fill) ? 0x3E : 0x22;
}

static void rate_text(char *buf, uint32_t n, uint32_t hz)
{
    if (hz % 1000u == 0u)
        snprintf(buf, n, "%ukHz", (unsigned)(hz / 1000u));
    else
        snprintf(buf, n, "%u.%ukHz", (unsigned)(hz / 1000u), (unsigned)((hz % 1000u) / 100u));
}

static void render_wait(uint8_t fb[UI_PAGES][UI_WIDTH], const ui_view_t *v)
{
    char buf[24];

    put_center(fb[0], "Reproductor de audio");
    invert(fb[0]);
    put_center(fb[2], "CE-1113  DE1-SoC");
    put_center(fb[4], "Iniciando el HPS...");
    snprintf(buf, sizeof(buf), "%u.%u s", (unsigned)(v->espera_ds / 10u), (unsigned)(v->espera_ds % 10u));
    put_center(fb[6], buf);
}

void ui_render(uint8_t fb[UI_PAGES][UI_WIDTH], const ui_view_t *v)
{
    char buf[48], rate[16];
    char icon;

    memset(fb, 0, UI_PAGES * UI_WIDTH);
    if (v->hps == UI_HPS_ESPERA) {
        render_wait(fb, v);
        return;
    }

    if (v->hps == UI_HPS_PERDIDO) {
        put_text(fb[0], 0, "! HPS sin respuesta");
    } else {
        icon = v->state == MBX_ST_PLAYING ? (char)ICONO_PLAY
             : v->state == MBX_ST_PAUSED  ? (char)ICONO_PAUSA : (char)ICONO_STOP;
        put_char(fb[0], 0, icon);
        put_text(fb[0], 2, mbx_state_name(v->state));
        if (v->total > 0) {
            snprintf(buf, sizeof(buf), "%02u/%02u", (unsigned)(v->track + 1u), (unsigned)v->total);
            put_right(fb[0], buf);
        }
    }
    invert(fb[0]);

    if (v->total == 0) {
        put_center(fb[2], "Sin canciones en la");
        put_center(fb[3], "carpeta de musica");
    } else {
        put_scroll(fb[1], v->title, v->scroll);
        put_scroll(fb[2], v->artist, v->scroll);
        put_scroll(fb[3], v->album, v->scroll);
        snprintf(buf, sizeof(buf), "%u:%02u / %u:%02u",
                 (unsigned)(v->elapsed_s / 60u), (unsigned)(v->elapsed_s % 60u),
                 (unsigned)(v->duration_s / 60u), (unsigned)(v->duration_s % 60u));
        put_text(fb[4], 0, buf);
        rate_text(rate, sizeof(rate), v->sample_rate);
        put_right(fb[4], rate);
        progress(fb[5], v->elapsed_s, v->duration_s);
    }

    put_text(fb[6], 0, "Filtro:");
    if (v->volume_pct < 0)
        snprintf(buf, sizeof(buf), "Vol fijo");
    else
        snprintf(buf, sizeof(buf), "Vol %d%%", v->volume_pct);
    put_right(fb[6], buf);
    put_text(fb[7], 0, filter_name[v->filter & 3u]);
}
