#include "ke_d/dpcsup.h"

#include <init/kdataseg.h>
#include <ke_d/dpcobj.h>
#include <ke_d/spinlock.h>
#include <ke_d/thredsup.h>

enum { MAX_TIMER_DPCS = 16 };

typedef struct _KTIMER_DPC {
    PKDPC Dpc;
    PKDEFERRED_ROUTINE Routine;
    PVOID Context;
} KTIMER_DPC;

void KiTimerListExpire(PLIST_ENTRY List, KIRQL Irql) {
    KTIMER_DPC Calls[MAX_TIMER_DPCS];
    LARGE_INTEGER SystemTime;
    PKTIMER Timer;
    PKDPC Dpc;
    LONGLONG Interval;
    LONG Count;
    LONG Index;

    SystemTime.QuadPart = KeTimeStampBundle.SystemTime.QuadPart;
    for (;;) {
        Count = 0;
        while (List->Flink != List) {
            Timer = CONTAINING_RECORD(List->Flink, KTIMER, TimerListEntry);
            Timer->Header.Inserted = FALSE;
            RemoveEntryList(&Timer->TimerListEntry);
            Timer->TimerListEntry.Flink = NULL;
            Timer->TimerListEntry.Blink = NULL;
            Timer->Header.SignalState = 1;
            if (Timer->Header.WaitListHead.Flink != &Timer->Header.WaitListHead) {
                KiWaitTest(Timer, 0);
            }
            if (Timer->Period) {
                Interval = (LONGLONG)Timer->Period * -10000;
                while (!KiInsertTreeTimer(Timer, Interval)) {
                }
            }
            Dpc = Timer->Dpc;
            if (Dpc) {
                if (Dpc->Number && Dpc->Number != GetKPCR->Prcb.Number + 1u) {
                    KeInsertQueueDpc(Dpc, (PVOID)SystemTime.LowPart, (PVOID)SystemTime.HighPart);
                } else {
                    Calls[Count].Dpc = Dpc;
                    Calls[Count].Routine = Dpc->DeferredRoutine;
                    Calls[Count].Context = Dpc->DeferredContext;
                    if (++Count == MAX_TIMER_DPCS) {
                        break;
                    }
                }
            }
        }
        if (Count != 0) {
            // Run callbacks without the dispatcher lock, relocking only after a full batch.
            KiUnlockDispatcherDatabase(DISPATCH_LEVEL);
            Index = 0;
            do {
                Calls[Index].Routine(Calls[Index].Dpc, Calls[Index].Context,
                                     (PVOID)SystemTime.LowPart, (PVOID)SystemTime.HighPart);
            } while (++Index < Count);
            if (Count == MAX_TIMER_DPCS) {
                KiLockDispatcherDatabaseAtRaisedIrql();
                continue;
            }
            KfLowerIrql(Irql);
            return;
        }
        break;
    }
    KiUnlockDispatcherDatabase(Irql);
}

void KiTimerExpiration(ULONG StartTick) {
    LIST_ENTRY Expired;
    ULONGLONG InterruptTime;
    ULONG Tick;
    LONG Index;
    LONG Last;
    PLIST_ENTRY Head;
    PLIST_ENTRY Tail;
    PKTIMER Timer;

    KiLockDispatcherDatabaseAtRaisedIrql();
    InterruptTime = KeTimeStampBundle.InterruptTime.QuadPart;
    Tick = *(volatile DWORD*)&KeTimeStampBundle.TickCount;
    if (Tick - StartTick >= TIMER_TABLE_SIZE) {
        Index = -1;
        Last = TIMER_TABLE_SIZE - 1;
    } else {
        Index = (StartTick - 1) & (TIMER_TABLE_SIZE - 1);
        Last = Tick & (TIMER_TABLE_SIZE - 1);
    }
    InitializeListHead(&Expired);
    do {
        Index = (Index + 1) & (TIMER_TABLE_SIZE - 1);
        Head = &KiTimerTableListHead[Index];
        while (Head->Flink != Head) {
            Timer = CONTAINING_RECORD(Head->Flink, KTIMER, TimerListEntry);
            if ((ULONGLONG)Timer->DueTime.QuadPart > InterruptTime) {
                break;
            }
            RemoveEntryList(&Timer->TimerListEntry);
            Tail = Expired.Blink;
            Timer->TimerListEntry.Flink = &Expired;
            Timer->TimerListEntry.Blink = Tail;
            Tail->Flink = &Timer->TimerListEntry;
            Expired.Blink = &Timer->TimerListEntry;
        }
    } while (Index != Last);
    KiTimerListExpire(&Expired, DISPATCH_LEVEL);
}
