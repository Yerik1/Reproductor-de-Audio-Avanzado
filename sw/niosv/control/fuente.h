#ifndef FUENTE_H
#define FUENTE_H

#include <stdint.h>

#define FUENTE_ANCHO 5
#define ICONO_PLAY   0x01
#define ICONO_PAUSA  0x02
#define ICONO_STOP   0x03

extern const uint8_t fuente_ascii[95][5];
extern const uint8_t fuente_iconos[3][5];

#endif
