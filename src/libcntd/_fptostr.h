#pragma once

typedef struct _strflt {
    int sign;
    int decpt;
    int flag;
    const char* mantissa;
} STRFLT;

typedef union {
    double value;
    unsigned short words[4];
    unsigned long parts[2];
} CRT_DOUBLE;

STRFLT* _fltout2(CRT_DOUBLE value, STRFLT* result, char* mantissa);
void _fptostr(char* buf, int digits, STRFLT* value);
