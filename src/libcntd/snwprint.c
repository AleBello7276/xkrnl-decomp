#include "stdio.h"

int _snwprintf(wchar_t* string, size_t count, const wchar_t* format, ...) {
    FILE stream;
    va_list args;
    int result;

    CRT_ASSERT(string != NULL, "swprintf.c", 109);
    CRT_ASSERT(format != NULL, "swprintf.c", 110);

    va_start(args, format);
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = (char*)string;
    stream._cnt = (int)(count * sizeof(wchar_t));
    result = _woutput(&stream, format, args);
    va_end(args);

    put_wide_null(&stream);
    return result;
}
