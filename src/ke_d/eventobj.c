#include "ke_d/eventobj.h"

#include <intrinsics.h>

enum { WaitAny = 1 };

LONG KePulseEvent(PKEVENT Event, LONG Increment, BOOLEAN Wait) {
    KIRQL OldIrql;
    LONG State;
    PKTHREAD Thread;

    ASSERT(Event->Header.Type == NotificationEvent || Event->Header.Type == SynchronizationEvent);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = Event->Header.SignalState;
    if (State == 0 && Event->Header.WaitListHead.Flink != &Event->Header.WaitListHead) {
        Event->Header.SignalState = 1;
        KiWaitTest(Event, Increment);
    }
    Event->Header.SignalState = 0;
    if (Wait) {
        Thread = GetKPCR->CurrentThread;
        Thread->WaitIrql = OldIrql;
        Thread->WaitNext = Wait;
    } else {
        KiUnlockDispatcherDatabase(OldIrql);
    }
    return State;
}

LONG KeResetEvent(PKEVENT Event) {
    KIRQL OldIrql;
    LONG State;

    ASSERT(Event->Header.Type == NotificationEvent || Event->Header.Type == SynchronizationEvent);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = Event->Header.SignalState;
    Event->Header.SignalState = 0;
    KiUnlockDispatcherDatabase(OldIrql);
    return State;
}

LONG KeSetEvent(PKEVENT Event, LONG Increment, BOOLEAN Wait) {
    KIRQL OldIrql;
    LONG State;
    PKTHREAD Thread;
    KWAIT_BLOCK* WaitBlock;
    PLIST_ENTRY Entry;

    ASSERT(Event->Header.Type == NotificationEvent || Event->Header.Type == SynchronizationEvent);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = Event->Header.SignalState;
    Entry = Event->Header.WaitListHead.Flink;
    if (Entry == &Event->Header.WaitListHead) {
        Event->Header.SignalState = 1;
    } else {
        WaitBlock = CONTAINING_RECORD(Entry, KWAIT_BLOCK, WaitListEntry);
        if (Event->Header.Type != NotificationEvent && WaitBlock->WaitType == WaitAny) {
            KiUnwaitThread(WaitBlock->Thread, WaitBlock->WaitKey, Increment);
        } else if (State == 0) {
            Event->Header.SignalState = 1;
            KiWaitTest(Event, Increment);
        }
    }
    if (Wait) {
        Thread = GetKPCR->CurrentThread;
        Thread->WaitNext = Wait;
        Thread->WaitIrql = OldIrql;
    } else {
        KiUnlockDispatcherDatabase(OldIrql);
    }
    return State;
}

void KeSetEventBoostPriority(PKEVENT Event, PKTHREAD* Thread) {
    KIRQL OldIrql;
    PKTHREAD Waiter;
    PLIST_ENTRY Entry;

    ASSERT(Event->Header.Type == SynchronizationEvent);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    Entry = Event->Header.WaitListHead.Flink;
    if (Entry == &Event->Header.WaitListHead) {
        Event->Header.SignalState = 1;
    } else {
        Waiter = CONTAINING_RECORD(Entry, KWAIT_BLOCK, WaitListEntry)->Thread;
        if (Thread) {
            *Thread = Waiter;
        }
        Waiter->Quantum = Waiter->Process->ThreadQuantum;
        KiUnwaitThread(Waiter, STATUS_SUCCESS, 1);
    }
    KiUnlockDispatcherDatabase(OldIrql);
}

void KeInitializeEvent(PKEVENT Event, EVENT_TYPE Type, BOOLEAN State) {
    Event->Header.Type = (UCHAR)Type;
    Event->Header.SignalState = State;
    InitializeListHead(&Event->Header.WaitListHead);
}
