#include "ctype.h"

int tolower(int c) {
    if (CRT_ISCTYPE(c, _UPPER)) {
        return c + ('a' - 'A');
    }
    return c;
}
