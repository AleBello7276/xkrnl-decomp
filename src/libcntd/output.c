#include "crt.h"

int _CrtDbgReport(int reportType, const char* file, int line, const char* module, const char* format, ...) {
    __debugbreak();
    return 0;
}
