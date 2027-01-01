#include "crt.h"

int mbtowc(unsigned short* dest, const char* src, size_t count) {
    CRT_ASSERT(MB_CUR_MAX == 1 || MB_CUR_MAX == 2, "mbtowc.c", 125);

    if (!src || !count) {
        return 0;
    }
    if (*src == '\0') {
        if (dest) {
            *dest = 0;
        }
        return 0;
    }
    if (dest) {
        *dest = (unsigned char)*src;
    }
    return 1;
}
