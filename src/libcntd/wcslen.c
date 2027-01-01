#include <types.h>

size_t wcslen(const WCHAR* str) {
    const WCHAR* end = str;
    while (*end++ != 0) {
    }
    return (size_t)(end - str) - 1;
}
