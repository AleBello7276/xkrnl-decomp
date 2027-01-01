#include "stdio.h"

int vsprintf(char* string, const char* format, va_list args) {
    FILE stream;
    int result;

    CRT_ASSERT(format != NULL, "vsprintf.c", 121);
    CRT_ASSERT(string != NULL, "vsprintf.c", 124);

    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = string;
    stream._cnt = INT_MAX;
    result = _output(&stream, format, args);

    if (string) {
        put_null_byte(&stream);
    }
    return result;
}

int _vscprintf(const char* format, va_list args) {
    FILE stream;

    CRT_ASSERT(format != NULL, "vsprintf.c", 167);

    stream._cnt = INT_MAX;
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = NULL;
    return _output(&stream, format, args);
}
