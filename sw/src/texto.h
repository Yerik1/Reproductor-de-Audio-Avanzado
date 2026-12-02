#ifndef TEXTO_H
#define TEXTO_H

#include <stddef.h>

/* Convierte un texto de metadatos a ASCII imprimible para la pantalla del Nios V.
 * Acepta UTF-8 y Latin-1: las letras acentuadas pasan a su letra base (a, e, n, ...),
 * las comillas y guiones tipograficos a su equivalente ASCII, los controles a espacio y
 * cualquier otro simbolo a '?'. Siempre termina dst en '\0'. */
void texto_ascii(char *dst, const char *src, size_t n);

#endif
