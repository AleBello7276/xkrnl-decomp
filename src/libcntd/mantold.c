#include <types.h>

int __addl(ULONG a, ULONG b, ULONG* result) {
    ULONG sum = a + b;
    int carry = 0;

    if (sum < a || sum < b) {
        carry = 1;
    }
    *result = sum;
    return carry;
}

// The 12-byte mantissa stores its most significant word first.
void __add_12(ULONG value[3], const ULONG addend[3]) {
    if (__addl(value[2], addend[2], &value[2])) {
        if (__addl(value[1], 1, &value[1])) {
            ++value[0];
        }
    }
    if (__addl(value[1], addend[1], &value[1])) {
        ++value[0];
    }
    value[0] += addend[0];
}

void __shl_12(ULONG value[3]) {
    ULONG lowCarry = value[2] >> 31;
    ULONG midCarry = value[1] >> 31;

    value[2] <<= 1;
    value[1] = (value[1] << 1) | lowCarry;
    value[0] = (value[0] << 1) | midCarry;
}

void __shr_12(ULONG value[3]) {
    ULONG highCarry = value[0] << 31;
    ULONG midCarry = value[1] << 31;

    value[0] >>= 1;
    value[1] = (value[1] >> 1) | highCarry;
    value[2] = (value[2] >> 1) | midCarry;
}
