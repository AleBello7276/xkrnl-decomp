#include "ex_d/alarm.h"

#include <halx_d/rtclock.h>
#include <ke_d/dispatcher.h>

LIST_ENTRY ExpAlarmList = {&ExpAlarmList, &ExpAlarmList};

// The hardware tracks only the earliest deadline in the sorted list.
static __forceinline NTSTATUS ExpProgramAlarm(PLARGE_INTEGER Now) {
    LARGE_INTEGER Interval;
    PEX_ALARM First = CONTAINING_RECORD(ExpAlarmList.Flink, EX_ALARM, ListEntry);

    Interval.QuadPart = First->DueTime.QuadPart - Now->QuadPart;
    if (Interval.QuadPart < 0) {
        Interval.QuadPart = 0;
    }
    return HalSetRealTimeClockAlarm(Now, &Interval, 0);
}

NTSTATUS ExSetAlarmOnRealTimeClockChange(PLARGE_INTEGER NewTime, PLARGE_INTEGER OldTime) {
    NTSTATUS Status = STATUS_SUCCESS;
    PLIST_ENTRY Entry;
    PEX_ALARM Alarm;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (ExpAlarmList.Flink != &ExpAlarmList) {
        LONGLONG Delta = NewTime->QuadPart - OldTime->QuadPart;
        for (Entry = ExpAlarmList.Flink; Entry != &ExpAlarmList; Entry = Entry->Flink) {
            Alarm = CONTAINING_RECORD(Entry, EX_ALARM, ListEntry);
            Alarm->DueTime.QuadPart += Delta;
        }
        Status = ExpProgramAlarm(NewTime);
        ASSERT(NT_SUCCESS(Status));
    }
    HalReleaseRealTimeClockLock();
    return Status;
}

void ExInitializeAlarm(PEX_ALARM Alarm) {
    Alarm->DueTime.QuadPart = 0;
    InitializeListHead(&Alarm->ListEntry);
}

NTSTATUS ExSetAlarm(PEX_ALARM Alarm, PLARGE_INTEGER Interval) {
    NTSTATUS Status;
    PLIST_ENTRY First;
    PLIST_ENTRY Entry;
    PEX_ALARM Next;
    PLIST_ENTRY Previous;
    LARGE_INTEGER Now;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    First = ExpAlarmList.Flink;
    if (Alarm->ListEntry.Flink != &Alarm->ListEntry) {
        RemoveEntryList(&Alarm->ListEntry);
    }
    Status = HalQueryRealTimeClock(&Now);
    if (NT_SUCCESS(Status)) {
        Alarm->DueTime.QuadPart = Interval->QuadPart + Now.QuadPart;
        for (Entry = ExpAlarmList.Flink; Entry != &ExpAlarmList; Entry = Entry->Flink) {
            Next = CONTAINING_RECORD(Entry, EX_ALARM, ListEntry);
            if (Alarm->DueTime.QuadPart < Next->DueTime.QuadPart) {
                break;
            }
        }
        Previous = Entry->Blink;
        Alarm->ListEntry.Flink = Entry;
        Alarm->ListEntry.Blink = Previous;
        Previous->Flink = &Alarm->ListEntry;
        Entry->Blink = &Alarm->ListEntry;
        if (ExpAlarmList.Flink == &Alarm->ListEntry || First != ExpAlarmList.Flink) {
            Status = ExpProgramAlarm(&Now);
            ASSERT(NT_SUCCESS(Status));
        }
    } else {
        ASSERT(NT_SUCCESS(Status));
    }
    HalReleaseRealTimeClockLock();
    return Status;
}

NTSTATUS ExCancelAlarm(PEX_ALARM Alarm) {
    NTSTATUS Status = STATUS_SUCCESS;
    PLIST_ENTRY First;
    LARGE_INTEGER Now;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (Alarm->ListEntry.Flink != &Alarm->ListEntry) {
        ASSERT(ExpAlarmList.Flink != &ExpAlarmList);
        First = ExpAlarmList.Flink;
        RemoveEntryList(&Alarm->ListEntry);
        ExInitializeAlarm(Alarm);
        if (ExpAlarmList.Flink == &ExpAlarmList) {
            Status = HalSetRealTimeClockAlarm(NULL, NULL, 0);
            ASSERT(NT_SUCCESS(Status));
        } else if (ExpAlarmList.Flink != First) {
            Status = HalQueryRealTimeClock(&Now);
            if (NT_SUCCESS(Status)) {
                Status = ExpProgramAlarm(&Now);
                ASSERT(NT_SUCCESS(Status));
            } else {
                ASSERT(NT_SUCCESS(Status));
            }
        }
    }
    HalReleaseRealTimeClockLock();
    return Status;
}
