#include "ke_d/semphobj.h"

#include <intrinsics.h>

enum { SemaphoreObject = 5 };

LONG KeReleaseSemaphore(PKSEMAPHORE Semaphore, LONG Increment, LONG Adjustment, BOOLEAN Wait) {
    KIRQL OldIrql;
    LONG State;
    LONG NewState;
    PKTHREAD Thread;

    ASSERT(Semaphore->Header.Type == SemaphoreObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = Semaphore->Header.SignalState;
    NewState = (LONG)((ULONG)State + (ULONG)Adjustment);
    if (NewState > Semaphore->Limit || NewState < State) {
        KiUnlockDispatcherDatabase(OldIrql);
        RtlRaiseStatus(STATUS_SEMAPHORE_LIMIT_EXCEEDED);
    }
    Semaphore->Header.SignalState = NewState;
    if (State == 0 && Semaphore->Header.WaitListHead.Flink != &Semaphore->Header.WaitListHead) {
        KiWaitTest(Semaphore, Increment);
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

void KeInitializeSemaphore(PKSEMAPHORE Semaphore, LONG Count, LONG Limit) {
    Semaphore->Header.Type = SemaphoreObject;
    Semaphore->Header.SignalState = Count;
    InitializeListHead(&Semaphore->Header.WaitListHead);
    Semaphore->Limit = Limit;
}
