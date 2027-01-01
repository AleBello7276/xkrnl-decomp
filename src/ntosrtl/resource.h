#pragma once

#include <krnl.h>

typedef struct _RTL_CRITICAL_SECTION {
    UCHAR EventType;
    UCHAR SpinCount;
    UCHAR Reserved[2];
    LONG SignalState;
    LIST_ENTRY WaitListHead;
    volatile LONG LockCount;
    LONG RecursionCount;
    struct _KTHREAD* OwningThread;
} RTL_CRITICAL_SECTION, *PRTL_CRITICAL_SECTION;

void RtlInitializeCriticalSectionAndSpinCount(PRTL_CRITICAL_SECTION CriticalSection, ULONG SpinCount);
void RtlInitializeCriticalSection(PRTL_CRITICAL_SECTION CriticalSection);
