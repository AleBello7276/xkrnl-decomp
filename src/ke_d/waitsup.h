#pragma once

#include <ke_d/mutntobj.h>

void KiWaitSatisfyAll(PKWAIT_BLOCK WaitBlock);

static __forceinline void KiSatisfyMutant(PKMUTANT Mutant, PKTHREAD Thread) {
    if (--Mutant->Header.SignalState == 0) {
        PLIST_ENTRY Previous;
        PLIST_ENTRY Next;
        PLIST_ENTRY Entry;

        Mutant->OwnerThread = Thread;
        if (Mutant->Abandoned == TRUE) {
            Mutant->Abandoned = FALSE;
            Thread->WaitStatus = STATUS_ABANDONED;
        }
        Previous = Thread->MutantListHead.Blink;
        Next = Previous->Flink;
        Mutant->MutantListEntry.Blink = Previous;
        Entry = &Mutant->MutantListEntry;
        Entry->Flink = Next;
        Next->Blink = Entry;
        Previous->Flink = Entry;
    }
}
