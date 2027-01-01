#include "crt.h"

#define _RT_FLOAT 2

void _fptrap(void) {
    _amsg_exit(_RT_FLOAT);
}
