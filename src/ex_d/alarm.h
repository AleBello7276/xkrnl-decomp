#pragma once

#include <krnl.h>

typedef struct _EX_ALARM {
    LARGE_INTEGER DueTime;
    LIST_ENTRY ListEntry;
} EX_ALARM, *PEX_ALARM;

NTSTATUS ExSetAlarmOnRealTimeClockChange(PLARGE_INTEGER NewTime, PLARGE_INTEGER OldTime);
void ExInitializeAlarm(PEX_ALARM Alarm);
NTSTATUS ExSetAlarm(PEX_ALARM Alarm, PLARGE_INTEGER Interval);
NTSTATUS ExCancelAlarm(PEX_ALARM Alarm);
