#ifndef CONSOLA_H
#define CONSOLA_H

/* Consola por la JTAG UART escrita directamente en sus registros.
 * No se bloquea si no hay un host conectado: tras 20 ms sin espacio en la FIFO descarta la
 * salida hasta que el bit AC indique de nuevo actividad del host. Asi el Nios V funciona igual
 * cuando arranca sin la PC conectada. */
void con_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif
