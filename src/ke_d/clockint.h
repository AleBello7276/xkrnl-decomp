#pragma once

#include <krnl.h>

#define IPI_CLOCK_LEVEL 0x70
#define CLOCK_LEVEL 0x74

PVOID KiClockInterrupt(PVOID TrapFrame, KIRQL OldIrql, volatile ULONGLONG* Controller);
PVOID KiIpiClockInterrupt(PVOID TrapFrame, KIRQL OldIrql, volatile ULONGLONG* Controller);
