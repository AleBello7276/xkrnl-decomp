#include "ke_d/timerobj.h"

#include "ke_d/dpcobj.h"

#include <init/kdataseg.h>
#include <intrinsics.h>

enum { TimerNotificationObject = 8, TimerSynchronizationObject = 9 };
enum { TIMER_OR_DPC_INVALID = 0xC7 };

void KeCheckForTimer(PVOID BaseAddress, ULONG Size) {
    ULONG_PTR Start = (ULONG_PTR)BaseAddress;
    ULONG_PTR End = Start + Size;
    KIRQL OldIrql;
    ULONG Index;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PKTIMER Timer;
    PKDPC Dpc;
    ULONG_PTR Routine;

    OldIrql = KfLockDispatcherDatabase();
    for (Index = 0; Index < TIMER_TABLE_SIZE; Index++) {
        Head = &KiTimerTableListHead[Index];
        Entry = Head->Flink;
        while (Entry != Head) {
            Timer = CONTAINING_RECORD(Entry, KTIMER, TimerListEntry);
            Entry = Entry->Flink;
            if ((ULONG_PTR)Timer > Start - sizeof(KTIMER) && (ULONG_PTR)Timer < End) {
                KeBugCheckEx(TIMER_OR_DPC_INVALID, 0, (ULONG_PTR)Timer, Start, End);
            }
            Dpc = Timer->Dpc;
            if (Dpc) {
                if ((ULONG_PTR)Dpc > Start - sizeof(KDPC) && (ULONG_PTR)Dpc < End) {
                    KeBugCheckEx(TIMER_OR_DPC_INVALID, 1, (ULONG_PTR)Dpc, Start, End);
                }
                Routine = (ULONG_PTR)Dpc->DeferredRoutine;
                if (Routine >= Start && Routine < End) {
                    KeBugCheckEx(TIMER_OR_DPC_INVALID, 2, Routine, Start, End);
                }
            }
        }
    }
    KiUnlockDispatcherDatabase(OldIrql);
}

void KeInitializeTimerEx(PKTIMER Timer, TIMER_TYPE Type, ULONG ProcessType) {
    KeCheckForTimer(Timer, sizeof(*Timer));
    Timer->Header.Type = (UCHAR)(TimerNotificationObject + Type);
    Timer->Header.Inserted = FALSE;
    Timer->Header.ProcessType = (UCHAR)ProcessType;
    Timer->Header.SignalState = 0;
    Timer->TimerListEntry.Flink = NULL;
    Timer->TimerListEntry.Blink = NULL;
    InitializeListHead(&Timer->Header.WaitListHead);
    Timer->DueTime.QuadPart = 0;
    Timer->Period = 0;
}

BOOLEAN KeCancelTimer(PKTIMER Timer) {
    KIRQL OldIrql;
    BOOLEAN Inserted;

    ASSERT(Timer->Header.Type == TimerNotificationObject || Timer->Header.Type == TimerSynchronizationObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    Inserted = Timer->Header.Inserted;
    if (Inserted) {
        Timer->Header.Inserted = FALSE;
        RemoveEntryList(&Timer->TimerListEntry);
        Timer->TimerListEntry.Flink = NULL;
        Timer->TimerListEntry.Blink = NULL;
    }
    KiUnlockDispatcherDatabase(OldIrql);
    return Inserted;
}

BOOLEAN KeSetTimerEx(PKTIMER Timer, LONGLONG DueTime, LONG Period, PKDPC Dpc) {
    KIRQL OldIrql;
    BOOLEAN Inserted;
    LARGE_INTEGER SystemTime;

    ASSERT(Timer->Header.Type == TimerNotificationObject || Timer->Header.Type == TimerSynchronizationObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    Inserted = Timer->Header.Inserted;
    if (Inserted) {
        Timer->Header.Inserted = FALSE;
        RemoveEntryList(&Timer->TimerListEntry);
        Timer->TimerListEntry.Flink = NULL;
        Timer->TimerListEntry.Blink = NULL;
    }
    Timer->Header.SignalState = 0;
    Timer->Dpc = Dpc;
    Timer->Period = Period;
    if (!KiInsertTreeTimer(Timer, DueTime)) {
        if (Timer->Header.WaitListHead.Flink != &Timer->Header.WaitListHead) {
            KiWaitTest(Timer, 0);
        }
        if (Dpc) {
            SystemTime.QuadPart = KeTimeStampBundle.SystemTime.QuadPart;
            KeInsertQueueDpc(Timer->Dpc, (PVOID)SystemTime.LowPart, (PVOID)SystemTime.HighPart);
        }
        if (Period) {
            DueTime = (LONGLONG)Timer->Period * -10000;
            while (!KiInsertTreeTimer(Timer, DueTime)) {
            }
        }
    }
    KiUnlockDispatcherDatabase(OldIrql);
    return Inserted;
}

BOOLEAN KeSetTimer(PKTIMER Timer, LONGLONG DueTime, PKDPC Dpc) {
    return KeSetTimerEx(Timer, DueTime, 0, Dpc);
}
