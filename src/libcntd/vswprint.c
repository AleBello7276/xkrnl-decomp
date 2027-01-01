#include "stdio.h"

int _vswprintf(wchar_t* string, const wchar_t* format, va_list args) {
    FILE stream;
    int result;

    CRT_ASSERT(string != NULL, "vswprint.c", 106);
    CRT_ASSERT(format != NULL, "vswprint.c", 107);

    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = (char*)string;
    stream._cnt = INT_MAX;
    result = _woutput(&stream, format, args);

    put_wide_null(&stream);
    return result;
}

int _vscwprintf(const wchar_t* format, va_list args) {
    FILE stream;

    CRT_ASSERT(format != NULL, "vswprint.c", 154);

    stream._cnt = INT_MAX;
    stream._flag = _IOWRT | _IOSTRG;
    stream._ptr = stream._base = NULL;
    return _woutput(&stream, format, args);
}
