#include "ke_d/mutntobj.h"

#include <intrinsics.h>

enum { MutantObject = 2 };

void KeInitializeMutant(PKMUTANT Mutant, BOOLEAN InitialOwner) {
    PKTHREAD Thread;
    KIRQL OldIrql;
    PLIST_ENTRY Previous;
    PLIST_ENTRY Next;
    PLIST_ENTRY Entry;

    Mutant->Header.Type = MutantObject;
    if (InitialOwner) {
        Thread = GetKPCR->CurrentThread;
        Mutant->Header.SignalState = 0;
        Mutant->OwnerThread = Thread;
        OldIrql = KfLockDispatcherDatabase();
        Previous = Thread->MutantListHead.Blink;
        Next = Previous->Flink;
        Mutant->MutantListEntry.Blink = Previous;
        Entry = &Mutant->MutantListEntry;
        Entry->Flink = Next;
        Next->Blink = Entry;
        Previous->Flink = Entry;
        KiUnlockDispatcherDatabase(OldIrql);
    } else {
        Mutant->Header.SignalState = 1;
        Mutant->OwnerThread = NULL;
    }
    InitializeListHead(&Mutant->Header.WaitListHead);
    Mutant->Abandoned = FALSE;
}

LONG KeReleaseMutant(PKMUTANT Mutant, LONG Increment, BOOLEAN Abandoned, BOOLEAN Wait) {
    KIRQL OldIrql;
    PKTHREAD Thread;
    LONG State;

    ASSERT(Mutant->Header.Type == MutantObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = Mutant->Header.SignalState;
    Thread = GetKPCR->CurrentThread;
    if (Abandoned) {
        Mutant->Abandoned = TRUE;
        Mutant->Header.SignalState = 1;
    } else {
        if (Mutant->OwnerThread != Thread) {
            KiUnlockDispatcherDatabase(OldIrql);
            RtlRaiseStatus(Mutant->Abandoned ? STATUS_ABANDONED : STATUS_MUTANT_NOT_OWNED);
        }
        Mutant->Header.SignalState++;
    }
    if (Mutant->Header.SignalState == 1) {
        if (State <= 0) {
            RemoveEntryList(&Mutant->MutantListEntry);
        }
        Mutant->OwnerThread = NULL;
        if (Mutant->Header.WaitListHead.Flink != &Mutant->Header.WaitListHead) {
            KiWaitTest(Mutant, Increment);
        }
    }
    if (Wait) {
        Thread->WaitNext = Wait;
        Thread->WaitIrql = OldIrql;
    } else {
        KiUnlockDispatcherDatabase(OldIrql);
    }
    return State;
}
