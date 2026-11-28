#include "oled.h"

#include "hw.h"

#define PIO_DATA   REG(OLED_PIO_BASE, 0x0)
#define PIO_DIR    REG(OLED_PIO_BASE, 0x4)
#define SDA        0x1u
#define SCL        0x2u
#define MEDIO_BIT  100u          /* 2 us a 50 MHz: SCL de unos 200 kHz */

#define CTRL_CMD   0x00u
#define CTRL_DATA  0x40u

static uint32_t dir;
static uint32_t addr;

static void hold(void)
{
    uint32_t t0 = MTIME_LO;

    while (MTIME_LO - t0 < MEDIO_BIT)
        ;
}

static void line(uint32_t bit, int high)
{
    if (high)
        dir &= ~bit;
    else
        dir |= bit;
    PIO_DIR = dir;
    hold();
}

static void i2c_start(void)
{
    line(SDA, 1);
    line(SCL, 1);
    line(SDA, 0);
    line(SCL, 0);
}

static void i2c_stop(void)
{
    line(SDA, 0);
    line(SCL, 1);
    line(SDA, 1);
}

static int i2c_write(uint32_t byte)
{
    uint32_t i;
    int ack;

    for (i = 0; i < 8u; i++) {
        line(SDA, (byte & 0x80u) != 0u);
        line(SCL, 1);
        line(SCL, 0);
        byte <<= 1;
    }
    line(SDA, 1);
    line(SCL, 1);
    ack = (PIO_DATA & SDA) == 0u;
    line(SCL, 0);
    return ack;
}

/* Libera el bus si un esclavo quedo a media transferencia tras un reset del Nios V. */
static void i2c_recover(void)
{
    uint32_t i;

    PIO_DATA = 0;
    dir = 0;
    PIO_DIR = 0;
    hold();
    for (i = 0; i < 9u && (PIO_DATA & SDA) == 0u; i++) {
        line(SCL, 0);
        line(SCL, 1);
    }
    i2c_stop();
}

static int send(uint32_t ctrl, const uint8_t *buf, uint32_t n)
{
    int ok;

    i2c_start();
    ok = i2c_write(addr << 1) && i2c_write(ctrl);
    while (ok && n--)
        ok = i2c_write(*buf++);
    i2c_stop();
    return ok ? 0 : -1;
}

static int probe(uint32_t a)
{
    int ack;

    i2c_start();
    ack = i2c_write(a << 1);
    i2c_stop();
    return ack;
}

uint32_t oled_init(void)
{
    static const uint8_t init_seq[] = {
        0xAE,             /* pantalla apagada */
        0xD5, 0x80,       /* divisor del reloj interno */
        0xA8, 0x3F,       /* 64 filas */
        0xD3, 0x00,       /* sin desplazamiento vertical */
        0x40,             /* linea inicial 0 */
        0x8D, 0x14,       /* bomba de carga interna */
        0x20, 0x00,       /* direccionamiento horizontal */
        0xA1,             /* columna 127 en SEG0 */
        0xC8,             /* barrido COM invertido */
        0xDA, 0x12,       /* configuracion de pines COM */
        0x81, 0xCF,       /* contraste */
        0xD9, 0xF1,       /* precarga */
        0xDB, 0x40,       /* nivel VCOMH */
        0xA4,             /* mostrar la RAM */
        0xA6,             /* sin inversion */
        0x2E,             /* sin desplazamiento por hardware */
        0xAF              /* pantalla encendida */
    };
    static const uint8_t blank[128];
    uint32_t p;

    i2c_recover();
    addr = probe(0x3Cu) ? 0x3Cu : (probe(0x3Du) ? 0x3Du : 0u);
    if (addr == 0u)
        return 0;
    if (send(CTRL_CMD, init_seq, sizeof(init_seq)) != 0) {
        addr = 0;
        return 0;
    }
    for (p = 0; p < 8u; p++)
        oled_page(p, blank);
    return addr;
}

int oled_page(uint32_t page, const uint8_t data[128])
{
    uint8_t cmd[6] = {0x21, 0x00, 0x7F, 0x22, 0x00, 0x00};

    if (addr == 0u)
        return -1;
    cmd[4] = cmd[5] = (uint8_t)(page & 7u);
    if (send(CTRL_CMD, cmd, sizeof(cmd)) != 0)
        return -1;
    return send(CTRL_DATA, data, 128u);
}
