#include "_fptostr.h"

#include <krnl.h>
#include <ntosrtl/movemem.h>

void _fptostr(char* buf, int digits, STRFLT* value) {
    char* p = buf;
    const char* mantissa = value->mantissa;

    // Reserve a leading zero for a possible carry when rounding.
    *p++ = '0';
    while (digits > 0) {
        *p++ = *mantissa ? *mantissa++ : '0';
        --digits;
    }
    *p = '\0';

    if (digits >= 0 && *mantissa >= '5') {
        while (*--p == '9') {
            *p = '0';
        }
        ++*p;
    }

    if (*buf == '1') {
        ++value->decpt;
    } else {
        RtlMoveMemory(buf, buf + 1, strlen(buf + 1) + 1);
    }
}
