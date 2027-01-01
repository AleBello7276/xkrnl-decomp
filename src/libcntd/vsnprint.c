#include "stdio.h"

int _vsnprintf(char* string, size_t count, const char* format, va_list args) {
    FILE stream;
    int result;

    CRT_ASSERT(format != NULL, "vsprintf.c", 121);

    stream._cnt = (int)count;
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = string;
    result = _output(&stream, format, args);

    if (string) {
        put_null_byte(&stream);
    }
    return result;
}
