#pragma once

#include <ob_d/ob.h>
#include <ke_d/timerobj.h>

typedef struct _ETIMER {
    KTIMER KeTimer;
    KDPC TimerDpc;
    KAPC TimerApc;
    LIST_ENTRY ActiveTimerListEntry;
    KSPIN_LOCK Lock;
    LONG Period;
    BOOLEAN ApcAssociated;
} ETIMER, *PETIMER;

typedef struct _TIMER_BASIC_INFORMATION {
    LARGE_INTEGER RemainingTime;
    BOOLEAN TimerState;
} TIMER_BASIC_INFORMATION, *PTIMER_BASIC_INFORMATION;

extern const OBJECT_TYPE ExTimerObjectType;

NTSTATUS NtCreateTimer(HANDLE* Handle, POBJECT_ATTRIBUTES Attributes, TIMER_TYPE Type);
NTSTATUS NtQueryTimer(HANDLE Handle, PTIMER_BASIC_INFORMATION Information);
NTSTATUS NtCancelTimer(HANDLE Handle, BOOLEAN* CurrentState);
NTSTATUS NtSetTimerEx(HANDLE Handle, PLARGE_INTEGER DueTime, PKNORMAL_ROUTINE ApcRoutine, UCHAR ApcMode,
                      PVOID ApcContext, BOOLEAN Resume, LONG Period, BOOLEAN* PreviousState);
void ExTimerRundown(void);
