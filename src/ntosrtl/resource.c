#include "resource.h"

#define SYNCHRONIZATION_EVENT 1

void RtlInitializeCriticalSectionAndSpinCount(PRTL_CRITICAL_SECTION CriticalSection, ULONG SpinCount) {
    PLIST_ENTRY WaitListHead = &CriticalSection->WaitListHead;

    CriticalSection->EventType = SYNCHRONIZATION_EVENT;
    CriticalSection->SignalState = 0;
    WaitListHead->Flink = WaitListHead;
    WaitListHead->Blink = WaitListHead;
    CriticalSection->LockCount = -1;
    CriticalSection->RecursionCount = 0;
    CriticalSection->OwningThread = NULL;

    // The spin count is stored in units of 256 iterations.
    SpinCount = ((SpinCount & 0x7FFFFFFF) + 0xFF) >> 8;
    if (SpinCount > 0xFF) {
        SpinCount = 0xFF;
    }
    CriticalSection->SpinCount = (UCHAR)SpinCount;
}

void RtlInitializeCriticalSection(PRTL_CRITICAL_SECTION CriticalSection) {
    RtlInitializeCriticalSectionAndSpinCount(CriticalSection, 0);
}
