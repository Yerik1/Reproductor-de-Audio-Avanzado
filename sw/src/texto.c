#include "texto.h"

/* Letra base de los codigos Latin-1 0xC0..0xFF (en UTF-8: 0xC3 0x80..0xBF). */
static const char base_latin1[65] =
    "AAAAAAACEEEEIIII"   /* 0xC0 - 0xCF */
    "DNOOOOOxOUUUUY?s"   /* 0xD0 - 0xDF */
    "aaaaaaaceeeeiiii"   /* 0xE0 - 0xEF */
    "dnooooo/ouuuuy?y";  /* 0xF0 - 0xFF */

static int cont(unsigned char c)
{
    return (c & 0xC0u) == 0x80u;
}

/* Simbolos de 0xA0..0xBF (no-break space, signos de apertura y comillas angulares). */
static char simbolo(unsigned char c)
{
    switch (c) {
    case 0xA0: return ' ';
    case 0xA1: return '!';
    case 0xAB: return '"';
    case 0xBB: return '"';
    case 0xBF: return '?';
    default:   return '?';
    }
}

/* Puntuacion tipografica U+2010..U+2026 (E2 80 xx). */
static char puntuacion(unsigned char c)
{
    if (c >= 0x90u && c <= 0x95u)
        return '-';
    if (c >= 0x98u && c <= 0x9Bu)
        return '\'';
    if (c >= 0x9Cu && c <= 0x9Fu)
        return '"';
    if (c == 0xA6u)
        return '.';
    return '?';
}

void texto_ascii(char *dst, const char *src, size_t n)
{
    const unsigned char *s = (const unsigned char *)src;
    size_t o = 0;
    int len, i;

    if (n == 0)
        return;
    while (*s && o + 1 < n) {
        unsigned char c = s[0];

        if (c < 0x80u) {
            dst[o++] = (char)(c < 0x20u || c == 0x7Fu ? ' ' : c);
            s++;
        } else if (c == 0xC3u && cont(s[1])) {
            dst[o++] = base_latin1[s[1] - 0x80u];
            s += 2;
        } else if (c == 0xC2u && cont(s[1])) {
            dst[o++] = simbolo(s[1]);
            s += 2;
        } else if (c == 0xE2u && s[1] == 0x80u && cont(s[2])) {
            dst[o++] = puntuacion(s[2]);
            s += 3;
        } else if (c >= 0xC4u && c <= 0xF4u && cont(s[1])) {
            len = c >= 0xF0u ? 4 : (c >= 0xE0u ? 3 : 2);
            for (i = 1; i < len && cont(s[i]); i++)
                ;
            dst[o++] = '?';
            s += i;
        } else if (c >= 0xC0u) {
            dst[o++] = base_latin1[c - 0xC0u];
            s++;
        } else {
            dst[o++] = simbolo(c);
            s++;
        }
    }
    dst[o] = '\0';
}
