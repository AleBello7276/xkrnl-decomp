#include "stdio.h"

int sprintf(char* string, const char* format, ...) {
    FILE stream;
    va_list args;
    int result;

    CRT_ASSERT(format != NULL, "sprintf.c", 124);
    CRT_ASSERT(string != NULL, "sprintf.c", 125);

    va_start(args, format);
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = string;
    stream._cnt = INT_MAX;
    result = _output(&stream, format, args);
    va_end(args);

    if (string) {
        put_null_byte(&stream);
    }
    return result;
}

int _scprintf(const char* format, ...) {
    FILE stream;
    va_list args;
    int result;

    CRT_ASSERT(format != NULL, "sprintf.c", 176);

    va_start(args, format);
    stream._cnt = INT_MAX;
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = NULL;
    result = _output(&stream, format, args);
    va_end(args);
    return result;
}
