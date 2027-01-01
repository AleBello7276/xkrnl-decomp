#include "ex_d/systime.h"

#include <ex_d/alarm.h>
#include <halx_d/rtclock.h>
#include <ke_d/eventobj.h>
#include <ke_d/miscc.h>
#include <ntosrtl/critsect.h>

RTL_CRITICAL_SECTION ExpTimeRefreshLock = {
    SynchronizationEvent, 0, {sizeof(KEVENT) / sizeof(ULONG), 0}, 0,
    {&ExpTimeRefreshLock.WaitListHead, &ExpTimeRefreshLock.WaitListHead}, -1, 0, NULL
};

NTSTATUS NtSetSystemTime(PLARGE_INTEGER SystemTime, PLARGE_INTEGER PreviousTime) {
    LARGE_INTEGER NewTime;
    LARGE_INTEGER OldTime;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    KeEnterCriticalRegion();
    RtlEnterCriticalSection(&ExpTimeRefreshLock);
    NewTime = *SystemTime;
    if ((ULONG)NewTime.HighPart <= 0x20000000) {
        KeSetSystemTime(&NewTime, &OldTime);
        HalSetRealTimeClock(&NewTime);
        ExSetAlarmOnRealTimeClockChange(&NewTime, &OldTime);
        if (PreviousTime) {
            *PreviousTime = OldTime;
        }
        RtlLeaveCriticalSection(&ExpTimeRefreshLock);
        KeLeaveCriticalRegion();
        Status = STATUS_SUCCESS;
    } else {
        RtlLeaveCriticalSection(&ExpTimeRefreshLock);
        KeLeaveCriticalRegion();
        Status = STATUS_INVALID_PARAMETER;
    }
    return Status;
}
