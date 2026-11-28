#include "consola.h"

#include <stdarg.h>
#include <stdio.h>

#include "hw.h"

#define JU_DATA   REG(JTAG_UART_BASE, 0x0)
#define JU_CTRL   REG(JTAG_UART_BASE, 0x4)
#define JU_AC     (1u << 10)
#define JU_IE     0x3u
#define JU_WAIT   (CLK_HZ / 50u)

static int host_off;

static void con_putc(char c)
{
    uint32_t ctrl = JU_CTRL;
    uint32_t t0;

    if (ctrl & JU_AC)
        host_off = 0;
    if ((ctrl >> 16) == 0u) {
        if (host_off)
            return;
        t0 = MTIME_LO;
        do {
            if (MTIME_LO - t0 > JU_WAIT) {
                host_off = 1;
                JU_CTRL = (ctrl & JU_IE) | JU_AC;
                return;
            }
            ctrl = JU_CTRL;
        } while ((ctrl >> 16) == 0u);
    }
    JU_DATA = (uint8_t)c;
}

void con_printf(const char *fmt, ...)
{
    char buf[192];
    va_list ap;
    int n, i;

    va_start(ap, fmt);
    n = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(buf) - 1)
        n = (int)sizeof(buf) - 1;
    for (i = 0; i < n; i++)
        con_putc(buf[i]);
}
