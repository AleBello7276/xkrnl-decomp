#pragma once

#include "ke_d/dispatcher.h"

typedef enum _TIMER_TYPE {
    NotificationTimer,
    SynchronizationTimer
} TIMER_TYPE;

void KeCheckForTimer(PVOID BaseAddress, ULONG Size);
void KeInitializeTimerEx(PKTIMER Timer, TIMER_TYPE Type, ULONG ProcessType);
BOOLEAN KeCancelTimer(PKTIMER Timer);
BOOLEAN KeSetTimerEx(PKTIMER Timer, LONGLONG DueTime, LONG Period, PKDPC Dpc);
BOOLEAN KeSetTimer(PKTIMER Timer, LONGLONG DueTime, PKDPC Dpc);
