/* Plano de control en el Nios V/m (bare metal).
 *   Botones por IRQ -> comandos al HPS por el buzon:
 *     KEY3 anterior   KEY2 stop   KEY1 reproducir/pausa   KEY0 siguiente
 *   Volumen: ADC CH0 -> VOLUME de audio_proc (fijo si el HPS lo indica en el buzon).
 *   Interfaz: pantalla OLED con estado, pista N/total, metadatos, tiempo, filtro y volumen;
 *   la misma informacion y la latencia de cada boton salen por la JTAG UART.
 *   El programa queda en la RAM inicializada del bitstream: arranca al configurarse la FPGA. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "audio_proc_regs.h"
#include "consola.h"
#include "hw.h"
#include "mailbox.h"
#include "oled.h"
#include "sys/alt_irq.h"
#include "ui.h"

#define AP(off)           REG(AUDIO_PROC_0_BASE, off)
#define KEY_INTMASK       REG(KEY_PIO_BASE, 0x8)
#define KEY_EDGECAP       REG(KEY_PIO_BASE, 0xC)
#define ADC_CH0           REG(ADC_BASE, 0x0)
#define ADC_AUTO_UPDATE   REG(ADC_BASE, 0x4)

#define T_UI       (CLK_HZ / 25u)      /* 40 ms entre recomposiciones de la pantalla */
#define T_SCROLL   (CLK_HZ / 10u * 3u) /* 300 ms por paso de desplazamiento */
#define T_REINTENTO (CLK_HZ * 2u)      /* nueva deteccion de la pantalla si no responde */

static const uint32_t key_cmd[4] = {MBX_CMD_NEXT, MBX_CMD_PLAY_PAUSE, MBX_CMD_STOP, MBX_CMD_PREV};
static const char *const key_name[4] = {"siguiente", "reproducir/pausa", "stop", "anterior"};
static const char *const filter_name[4] = {
    "Bypass", "Pasa-bajos 1 kHz", "Pasa-altos 2 kHz", "Pasa-banda 300-3400 Hz"
};

static volatile uint32_t key_count[4];
static volatile uint32_t key_tick[4];

static uint8_t fb_new[UI_PAGES][UI_WIDTH];
static uint8_t fb_sent[UI_PAGES][UI_WIDTH];
static uint32_t dirty;

static void key_isr(void *context)
{
    uint32_t edges = KEY_EDGECAP;
    uint32_t now = MTIME_LO;
    int i;

    (void)context;
    KEY_EDGECAP = edges;
    for (i = 0; i < 4; i++) {
        if (edges & (1u << i)) {
            key_count[i]++;
            key_tick[i] = now;
        }
    }
}

static uint32_t volume_from_adc(uint32_t raw)
{
    uint32_t v = raw & 0xFFFu;
    uint32_t g = (v * v) >> 9;

    return g > AP_VOL_UNITY ? AP_VOL_UNITY : g;
}

static uint32_t bcd_seconds(uint32_t t)
{
    return (((t >> 12) & 0xFu) * 10u + ((t >> 8) & 0xFu)) * 60u
         + ((t >> 4) & 0xFu) * 10u + (t & 0xFu);
}

static void show_status(const mbx_status_t *s, uint32_t filter)
{
    uint32_t d = s->duration_ms / 1000u;

    con_printf("\n[%s] Pista %u/%u\n", mbx_state_name(s->state), (unsigned)s->track + 1, (unsigned)s->total);
    con_printf("  Titulo : %s\n  Artista: %s\n  Album  : %s\n", s->title, s->artist, s->album);
    con_printf("  Duracion %u:%02u | %u Hz, %u canal(es) | Filtro: %s\n",
               (unsigned)(d / 60u), (unsigned)(d % 60u), (unsigned)s->sample_rate,
               (unsigned)s->channels, filter_name[filter & 3u]);
}

/* Compone la pantalla y marca las paginas que cambiaron. */
static void ui_update(const ui_view_t *v)
{
    uint32_t p;

    ui_render(fb_new, v);
    for (p = 0; p < UI_PAGES; p++)
        if (memcmp(fb_new[p], fb_sent[p], UI_WIDTH) != 0)
            dirty |= 1u << p;
}

/* Envia como maximo una pagina por vuelta para no retrasar la atencion de los botones. */
static int ui_flush(void)
{
    uint32_t p;

    for (p = 0; p < UI_PAGES; p++) {
        if (dirty & (1u << p)) {
            if (oled_page(p, fb_new[p]) != 0)
                return -1;
            memcpy(fb_sent[p], fb_new[p], UI_WIDTH);
            dirty &= ~(1u << p);
            break;
        }
    }
    return 0;
}

int main(void)
{
    volatile mailbox_t *mb = (volatile mailbox_t *)MAILBOX_BASE;
    uint32_t seen[4] = {0, 0, 0, 0};
    uint32_t pend_idx = 0, pend_tick = 0, last_seq = 0xFFFFFFFFu, last_filter = 0xFFu;
    uint32_t last_time = 0xFFFFFFFFu, last_beat = 0, beat_tick = 0;
    uint32_t t_ui, t_scroll, t_oled, raw = 0;
    int pend = -1, ready = 0, hps_alive = 1, oled = 0, k;
    mbx_status_t st;
    ui_view_t view;

    memset(&st, 0, sizeof(st));
    memset(&view, 0, sizeof(view));
    view.title = st.title;
    view.artist = st.artist;
    view.album = st.album;

    ADC_AUTO_UPDATE = 1;
    KEY_EDGECAP = 0xF;
    KEY_INTMASK = 0xF;
    if (alt_ic_isr_register(KEY_PIO_IRQ_INTERRUPT_CONTROLLER_ID, KEY_PIO_IRQ, key_isr, NULL, NULL) != 0)
        con_printf("ERROR: no se pudo registrar la ISR de KEY\n");

    con_printf("\n=== Reproductor: control Nios V ===\n");
    con_printf("KEY3 anterior | KEY2 stop | KEY1 reproducir/pausa | KEY0 siguiente\n");
    oled = oled_init() != 0u;
    con_printf(oled ? "Pantalla OLED detectada\n" : "Pantalla OLED no detectada\n");
    con_printf("Esperando al HPS...\n");
    dirty = 0xFFu;
    t_ui = t_scroll = t_oled = MTIME_LO;

    for (;;) {
        uint32_t now = MTIME_LO;
        uint32_t seq, filter, t;

        if (!ready && mbx_ready(mb)) {
            ready = 1;
            last_beat = mb->heartbeat;
            beat_tick = now;
            con_printf("HPS listo a los %u.%u s de configurada la FPGA%s\n",
                       (unsigned)(now / CLK_HZ), (unsigned)((now % CLK_HZ) / (CLK_HZ / 10u)),
                       (mb->flags & MBX_FLAG_FIXED_VOL) ? " (volumen fijo)" : "");
        }

        for (k = 0; k < 4; k++) {
            if (key_count[k] == seen[k])
                continue;
            seen[k] = key_count[k];
            if (!ready) {
                con_printf("KEY%d ignorado: el HPS no esta listo\n", k);
                continue;
            }
            if (mbx_push_cmd(mb, key_cmd[k])) {
                pend      = k;
                pend_idx  = mb->cmd_head;
                pend_tick = key_tick[k];
            }
        }
        if (pend >= 0 && (int32_t)(mb->cmd_tail - pend_idx) >= 0) {
            uint32_t us = (MTIME_LO - pend_tick) / (CLK_HZ / 1000000u);

            con_printf("KEY%d %s: aplicado por el HPS en %u.%03u ms\n", pend, key_name[pend],
                       (unsigned)(us / 1000u), (unsigned)(us % 1000u));
            pend = -1;
        }

        raw = ADC_CH0 & 0xFFFu;
        AP(AP_REG_VOLUME) = (ready && !(mb->flags & MBX_FLAG_FIXED_VOL)) ? volume_from_adc(raw)
                                                                          : AP_VOL_UNITY;
        filter = AP_STATUS_FILTER(AP(AP_REG_STATUS));
        t = AP(AP_REG_TIME);

        if (ready) {
            if (mb->heartbeat != last_beat) {
                last_beat = mb->heartbeat;
                beat_tick = now;
                if (!hps_alive)
                    con_printf("HPS responde de nuevo\n");
                hps_alive = 1;
            } else if (hps_alive && now - beat_tick > CLK_HZ) {
                hps_alive = 0;
                con_printf("HPS sin respuesta\n");
            }

            if (mbx_read_status(mb, &st, &seq) && (seq != last_seq || filter != last_filter)) {
                last_seq    = seq;
                last_filter = filter;
                show_status(&st, filter);
            }
            if (t != last_time) {
                last_time = t;
                con_printf("\r  Tiempo %X%X:%X%X ", (unsigned)(t >> 12) & 0xFu, (unsigned)(t >> 8) & 0xFu,
                           (unsigned)(t >> 4) & 0xFu, (unsigned)t & 0xFu);
            }
        }

        if (now - t_scroll >= T_SCROLL) {
            t_scroll = now;
            view.scroll++;
        }
        if (now - t_ui >= T_UI) {
            t_ui = now;
            view.hps         = !ready ? UI_HPS_ESPERA : (hps_alive ? UI_HPS_LISTO : UI_HPS_PERDIDO);
            view.espera_ds   = now / (CLK_HZ / 10u);
            view.state       = st.state;
            view.track       = st.track;
            view.total       = st.total;
            view.elapsed_s   = bcd_seconds(t);
            view.duration_s  = (st.duration_ms + 500u) / 1000u;
            view.sample_rate = st.sample_rate;
            view.filter      = filter;
            view.volume_pct  = (mb->flags & MBX_FLAG_FIXED_VOL) ? -1 : (int)((raw * 100u + 2047u) / 4095u);
            ui_update(&view);
        }

        if (oled) {
            if (ui_flush() != 0) {
                oled = 0;
                t_oled = now;
                con_printf("Pantalla OLED sin respuesta\n");
            }
        } else if (now - t_oled >= T_REINTENTO) {
            t_oled = now;
            if (oled_init() != 0u) {
                oled = 1;
                dirty = 0xFFu;
                memset(fb_sent, 0, sizeof(fb_sent));
                con_printf("Pantalla OLED detectada\n");
            }
        }
    }
    return 0;
}
