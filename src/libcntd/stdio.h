#pragma once

#include "crt.h"

typedef unsigned short wchar_t;
typedef char* va_list;

// On Xbox 360, the format pointer occupies the end of its argument slot.
#define va_start(args, last) ((args) = (char*)(&(last) + 1))
#define va_end(args) ((args) = NULL)

typedef struct _iobuf {
    char* _ptr;
    int _cnt;
    char* _base;
    int _flag;
    int _file;
    int _charbuf;
    int _bufsiz;
    char* _tmpfname;
} FILE;

#define _IOWRT 0x0002
#define _IOSTRG 0x0040
#define INT_MAX 0x7fffffff

// The NT runtime uses the compiler intrinsic to locate variadic arguments.
void __va_start(va_list* Args, ...);
int _snprintf(char* Buffer, size_t Count, const char* Format, ...);
int _vsnprintf(char* Buffer, size_t Count, const char* Format, va_list Args);

int _output(FILE* stream, const char* format, va_list args);
int _woutput(FILE* stream, const wchar_t* format, va_list args);

static __forceinline void put_null_byte(FILE* stream) {
    if (--stream->_cnt >= 0) {
        *stream->_ptr++ = '\0';
    }
}

// The stream tracks space in bytes, including each byte of the wide terminator.
static __forceinline void put_wide_null(FILE* stream) {
    put_null_byte(stream);
    put_null_byte(stream);
}
