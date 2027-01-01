// Offsets used by the 21256.18_D PowerPC code. Compile with the target compiler.
#include "layout.h"

#include <ntosrtl/ntosrtl.h>

OFFSET(IMAGE_NT_HEADERS, SizeOfImage, 0x50);
OFFSET(IMAGE_NT_HEADERS, CheckSum, 0x58);
OFFSET(IMAGE_NT_HEADERS, DataDirectory, 0x78);

WIDTH(IMAGE_SECTION_HEADER, 0x28);

OFFSET(KD_DEBUG_MONITOR, Notify, 0x18);

WIDTH(KD_SYMBOLS_INFO, 0x10);

WIDTH(RTL_CRITICAL_SECTION, 0x1c);
OFFSET(RTL_CRITICAL_SECTION, SpinCount, 0x1);
OFFSET(RTL_CRITICAL_SECTION, LockCount, 0x10);
OFFSET(RTL_CRITICAL_SECTION, RecursionCount, 0x14);
OFFSET(RTL_CRITICAL_SECTION, OwningThread, 0x18);

OFFSET(XEX_HEADER, Fields, 0x18);
