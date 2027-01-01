#include "stdio.h"

int _snprintf(char* string, size_t count, const char* format, ...) {
    FILE stream;
    va_list args;
    int result;

    CRT_ASSERT(format != NULL, "sprintf.c", 124);
    CRT_ASSERT(string != NULL, "sprintf.c", 125);

    va_start(args, format);
    stream._cnt = (int)count;
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = string;
    result = _output(&stream, format, args);
    va_end(args);

    if (string) {
        put_null_byte(&stream);
    }
    return result;
}
