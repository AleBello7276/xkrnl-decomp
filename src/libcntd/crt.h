#pragma once

#include <intrinsics.h>
#include <types.h>

extern const int __mb_cur_max;
extern const char __decimal_point[];
extern const int __decimal_point_length;

#define MB_CUR_MAX __mb_cur_max

void _amsg_exit(int error);
int _CrtDbgReport(int reportType, const char* file, int line, const char* module, const char* format, ...);

// Preserve the source locations reported by the original debug CRT.
#define CRT_SOURCE_DIR "e:\\bt\\14ed03\\core\\private\\flash\\corelibs\\crt\\libcnt\\"
#define CRT_ASSERT(expr, file, line)                                                                          \
    do {                                                                                                      \
        if (!(expr) && _CrtDbgReport(2, CRT_SOURCE_DIR file, line, NULL, #expr) == 1) {                         \
            __debugbreak();                                                                                   \
        }                                                                                                     \
    } while (0)
