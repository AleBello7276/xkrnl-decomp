#include "stdio.h"

int _vsnwprintf(wchar_t* string, size_t count, const wchar_t* format, va_list args) {
    FILE stream;
    int result;

    CRT_ASSERT(string != NULL, "vswprint.c", 106);
    CRT_ASSERT(format != NULL, "vswprint.c", 107);

    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = (char*)string;
    stream._cnt = (int)(count * sizeof(wchar_t));
    result = _woutput(&stream, format, args);

    put_wide_null(&stream);
    return result;
}
