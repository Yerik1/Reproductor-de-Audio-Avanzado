#ifndef OLED_H
#define OLED_H

/* Pantalla OLED SSD1306 de 128x64 por I2C a traves de un PIO bidireccional.
 * Las lineas se manejan en colector abierto: 0 en el registro de datos y el bit de direccion
 * en 1 para llevarlas a bajo; en 0 las sube la resistencia de pull-up del modulo. */
#include <stdint.h>

/* Detecta la pantalla en 0x3C o 0x3D, la configura y la borra. Retorna la direccion o 0. */
uint32_t oled_init(void);

/* Envia una pagina (8 filas x 128 columnas). Retorna 0 si la pantalla respondio. */
int oled_page(uint32_t page, const uint8_t data[128]);

#endif
