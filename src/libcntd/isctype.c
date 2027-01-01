#include "ctype.h"

int _chvalidator(int c, int mask) {
    CRT_ASSERT((unsigned)(c + 1) <= 256, "isctype.c", 90);
    return _pctype[c] & mask;
}

int _isctype(int c, int mask) {
    if ((unsigned)c + 1 <= 256) {
        return _pctype[c] & mask;
    }
    return 0;
}
