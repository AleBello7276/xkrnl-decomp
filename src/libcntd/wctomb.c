#include <types.h>

int wctomb(char* dest, unsigned short wc) {
    if (!dest) {
        return 0;
    }
    if (wc > 0xFF) {
        return -1;
    }
    *dest = (char)wc;
    return 1;
}
