#pragma once

#include "crt.h"

enum {
    _UPPER = 0x01,
    _LOWER = 0x02,
    _DIGIT = 0x04,
    _SPACE = 0x08,
    _PUNCT = 0x10,
    _CONTROL = 0x20,
    _BLANK = 0x40,
    _HEX = 0x80
};

extern const unsigned short* _pctype;
extern const unsigned short* _pwctype;

const unsigned short* __pctype_func(void);
int _chvalidator(int c, int mask);
int _isctype(int c, int mask);
int tolower(int c);

#define CRT_ISCTYPE(c, mask) (MB_CUR_MAX > 1 ? _isctype(c, mask) : _chvalidator(c, mask))
