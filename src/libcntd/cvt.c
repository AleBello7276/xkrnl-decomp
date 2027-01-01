#include "_fptostr.h"
#include "ctype.h"

#include <krnl.h>
#include <ntosrtl/movemem.h>

void _forcdecpt(char* str) {
    char saved;
    char next;

    if (tolower(*str) != 'e') {
        do {
            ++str;
        } while (CRT_ISCTYPE(*str, _DIGIT));
    }

    saved = *str;
    *str++ = '.';
    do {
        next = *str;
        *str = saved;
        saved = next;
    } while (*str++);
}

void _cropzeros(char* str) {
    char* exponent;

    while (*str && *str != '.') {
        ++str;
    }
    if (!*str++) {
        return;
    }

    while (*str && *str != 'e' && *str != 'E') {
        ++str;
    }
    // Preserve the exponent, if present, while trimming the fraction.
    exponent = str;
    while (*--str == '0') {
    }
    if (*str == '.') {
        --str;
    }
    while ((*++str = *exponent++) != 0) {
    }
}

static char* fn_8014F7E8(char* buffer, int precision, int uppercase, STRFLT* value, char general) {
    char* p;
    int exponent;

    // General format has already written the digits without room for a point.
    if (general) {
        p = buffer + (value->sign == '-');
        if (precision > 0) {
            RtlMoveMemory(p + 1, p, strlen(p) + 1);
        }
    }

    p = buffer;
    if (value->sign == '-') {
        *p++ = '-';
    }
    if (precision > 0) {
        p[0] = p[1];
        *++p = '.';
    }

    p += !general + precision;
    memcpy(p, "e+000", 6);
    if (uppercase) {
        *p = 'E';
    }

    ++p;
    if (*value->mantissa != '0') {
        exponent = value->decpt - 1;
        if (exponent < 0) {
            exponent = -exponent;
            *p = '-';
        }
        ++p;
        if (exponent >= 100) {
            *p += (char)(exponent / 100);
            exponent %= 100;
        }
        ++p;
        if (exponent >= 10) {
            *p += (char)(exponent / 10);
            exponent %= 10;
        }
        *++p += (char)exponent;
    }
    return buffer;
}

char* _cftoe(const CRT_DOUBLE* value, char* buffer, int precision, int uppercase) {
    STRFLT number;
    char mantissa[22];

    _fltout2(*value, &number, mantissa);
    _fptostr(buffer + (number.sign == '-') + (precision > 0), precision + 1, &number);
    fn_8014F7E8(buffer, precision, uppercase, &number, 0);
    return buffer;
}

static char* fn_8014F9E0(char* buffer, int precision, STRFLT* value, char general) {
    char* p;
    int exponent = value->decpt - 1;

    if (general && exponent == precision) {
        p = buffer + (value->sign == '-') + exponent;
        p[0] = '0';
        p[1] = '\0';
    }

    p = buffer;
    if (value->sign == '-') {
        *p++ = '-';
    }

    if (value->decpt <= 0) {
        RtlMoveMemory(p + 1, p, strlen(p) + 1);
        *p++ = '0';
    } else {
        p += value->decpt;
    }

    if (precision > 0) {
        RtlMoveMemory(p + 1, p, strlen(p) + 1);
        *p++ = '.';

        if (value->decpt < 0) {
            if (general) {
                precision = -value->decpt;
            } else {
                precision = precision < -value->decpt ? precision : -value->decpt;
            }
            if (precision) {
                RtlMoveMemory(p + precision, p, strlen(p) + 1);
            }
            memset(p, '0', precision);
        }
    }

    return buffer;
}

char* _cftof(const CRT_DOUBLE* value, char* buffer, int precision) {
    STRFLT number;
    char mantissa[22];

    _fltout2(*value, &number, mantissa);
    _fptostr(buffer + (number.sign == '-'), number.decpt + precision, &number);
    fn_8014F9E0(buffer, precision, &number, 0);
    return buffer;
}

char* _cftog(const CRT_DOUBLE* value, char* buffer, int precision, int uppercase) {
    STRFLT number;
    char mantissa[22];
    char* digits;
    int originalExponent;
    int exponent;
    char carry;

    _fltout2(*value, &number, mantissa);
    digits = buffer + (number.sign == '-');
    originalExponent = number.decpt - 1;
    _fptostr(digits, precision, &number);
    exponent = number.decpt - 1;
    carry = exponent > originalExponent;

    if (exponent < -4 || exponent >= precision) {
        return fn_8014F7E8(buffer, precision, uppercase, &number, 1);
    }
    // Discard the extra digit from rounding up to the next power of ten.
    if (carry) {
        while (*digits++) {
        }
        digits[-2] = 0;
    }
    return fn_8014F9E0(buffer, precision, &number, 1);
}

void _cfltcvt(const CRT_DOUBLE* value, char* buffer, int format, int precision, int uppercase) {
    if (format == 'e' || format == 'E') {
        _cftoe(value, buffer, precision, uppercase);
    } else if (format == 'f') {
        _cftof(value, buffer, precision);
    } else {
        _cftog(value, buffer, precision, uppercase);
    }
}
