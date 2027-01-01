#include "_fptostr.h"

#include <krnl.h>

// Xbox extended precision uses a 16-bit sign/exponent and a 64-bit significand.
#pragma pack(push, 1)
typedef struct {
    USHORT signExponent;
    ULONG high;
    ULONG low;
} CRT_LDOUBLE;
#pragma pack(pop)

typedef struct {
    SHORT decpt;
    char sign;
    char length;
    char digits[22];
} I10_RESULT;

int $I10_OUTPUT(CRT_LDOUBLE value, int precision, int flags, I10_RESULT* result);

void __dtold(CRT_LDOUBLE* result, const CRT_DOUBLE* input) {
    USHORT exponent = (input->words[0] >> 4) & 0x7ff;
    USHORT sign = input->words[0] & 0x8000;
    ULONG high = input->parts[0] & 0xfffff;
    ULONG low = input->parts[1];
    ULONG integerBit = 0x80000000;

    switch (exponent) {
    case 0:
        if (high == 0 && low == 0) {
            result->signExponent = sign;
            result->high = 0;
            result->low = 0;
            return;
        }
        exponent += 0x3c01;
        integerBit = 0;
        break;
    case 0x7ff:
        exponent = 0x7fff;
        break;
    default:
        exponent += 0x3c00;
        break;
    }

    result->low = low << 11;
    result->high = (low >> 21) | (high << 11) | integerBit;
    while (!(result->high & 0x80000000)) {
        ULONG carry = result->low >> 31;
        result->low <<= 1;
        // The original OR at 0x8014FF78 has its two source registers reversed.
        result->high = (result->high << 1) | carry;
        --exponent;
    }
    result->signExponent = sign | exponent;
}

STRFLT* _fltout2(CRT_DOUBLE value, STRFLT* result, char* mantissa) {
    CRT_LDOUBLE extended;
    I10_RESULT converted;

    __dtold(&extended, &value);
    result->flag = $I10_OUTPUT(extended, 17, 0, &converted);
    result->sign = converted.sign;
    result->decpt = converted.decpt;
    strcpy(mantissa, converted.digits);
    result->mantissa = mantissa;
    return result;
}
