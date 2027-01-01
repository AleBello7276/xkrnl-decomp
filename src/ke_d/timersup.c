#include "ke_d/dispatcher.h"

#include <init/kdataseg.h>

extern ULONG KiMaximumSearchCount;

ULONG KiComputeTimerTableIndex(LONGLONG Interval, ULONGLONG InterruptTime, PKTIMER Timer);

static __forceinline void KiInsertTimerAfter(PLIST_ENTRY Position, PKTIMER Timer) {
    PLIST_ENTRY Next = Position->Flink;

    Timer->TimerListEntry.Blink = Position;
    Timer->TimerListEntry.Flink = Next;
    Next->Blink = &Timer->TimerListEntry;
    Position->Flink = &Timer->TimerListEntry;
}

ULONG KiInsertTimerTable(LONGLONG Interval, ULONGLONG InterruptTime, PKTIMER Timer) {
    ULONG Index;
    ULONG Count;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;

    Index = KiComputeTimerTableIndex(Interval, InterruptTime, Timer);
    Head = &KiTimerTableListHead[Index];
    Count = 0;
    for (Entry = Head->Blink; Entry != Head; Entry = Entry->Blink) {
        if (++Count > KiMaximumSearchCount) {
            KiMaximumSearchCount = Count;
        }
        if ((ULONGLONG)Timer->DueTime.QuadPart >=
            (ULONGLONG)CONTAINING_RECORD(Entry, KTIMER, TimerListEntry)->DueTime.QuadPart) {
            KiInsertTimerAfter(Entry, Timer);
            return TRUE;
        }
    }
    // The earliest timer may have expired during the search.
    KiInsertTimerAfter(Head, Timer);
    // The original loads DueTime before InterruptTime here (0x8009EAB8).
    if ((ULONGLONG)Timer->DueTime.QuadPart <= (ULONGLONG)KeTimeStampBundle.InterruptTime.QuadPart) {
        Timer->Header.Inserted = FALSE;
        RemoveEntryList(&Timer->TimerListEntry);
        Timer->TimerListEntry.Flink = NULL;
        Timer->TimerListEntry.Blink = NULL;
        Timer->Header.SignalState = 1;
    }
    return Timer->Header.Inserted;
}

ULONG KiInsertTreeTimer(PKTIMER Timer, LONGLONG DueTime) {
    LONGLONG SystemTime;

    Timer->Header.Inserted = TRUE;
    Timer->Header.Absolute = FALSE;
    if (!Timer->Period) {
        Timer->Header.SignalState = 0;
    }
    if (DueTime >= 0) {
        // The original uses r10 for the timestamp bundle and r11 for the system time.
        SystemTime = KeTimeStampBundle.SystemTime.QuadPart;
        DueTime = SystemTime - DueTime;
        if (DueTime >= 0) {
            Timer->Header.SignalState = 1;
            Timer->Header.Inserted = FALSE;
            return FALSE;
        }
        Timer->Header.Absolute = TRUE;
    }
    return KiInsertTimerTable(DueTime, KeTimeStampBundle.InterruptTime.QuadPart, Timer);
}

ULONG KiReinsertTreeTimer(PKTIMER Timer, LARGE_INTEGER DueTime) {
    ULONGLONG InterruptTime;
    LONGLONG Interval;

    Timer->Header.Inserted = TRUE;
    if (!Timer->Period) {
        Timer->Header.SignalState = 0;
    }

    InterruptTime = KeTimeStampBundle.InterruptTime.QuadPart;
    Interval = InterruptTime - DueTime.QuadPart;
    if (Interval >= 0) {
        Timer->Header.SignalState = 1;
        Timer->Header.Inserted = FALSE;
        return FALSE;
    }

    return KiInsertTimerTable(Interval, InterruptTime, Timer);
}

void KiRemoveAllTitleTimers(void) {
    KIRQL OldIrql;
    ULONG Index;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PKTIMER Timer;

    OldIrql = KfLockDispatcherDatabase();
    for (Index = 0; Index < TIMER_TABLE_SIZE; Index++) {
        Head = &KiTimerTableListHead[Index];
        Entry = Head->Flink;
        while (Entry != Head) {
            Timer = CONTAINING_RECORD(Entry, KTIMER, TimerListEntry);
            Entry = Entry->Flink;
            if (Timer->Header.ProcessType == 1) {
                Timer->Header.Inserted = FALSE;
                RemoveEntryList(&Timer->TimerListEntry);
                Timer->TimerListEntry.Flink = NULL;
                Timer->TimerListEntry.Blink = NULL;
            }
        }
    }
    KiUnlockDispatcherDatabase(OldIrql);
}
