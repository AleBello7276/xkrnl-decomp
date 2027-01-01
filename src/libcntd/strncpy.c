#include <types.h>

char* strncpy(char* dest, const char* src, size_t count) {
    char* start = dest;

    while (count && (*dest++ = *src++) != 0) {
        --count;
    }

    if (count) {
        // The copy loop already wrote the first terminator.
        while (--count) {
            *dest++ = 0;
        }
    }

    return start;
}
