#include "ke_d/apcobj.h"

#include <ke_d/apcsup.h>
#include <ke_d/spinlock.h>

enum { ApcObject = 0x12, KernelMode = 0 };

void KeInitializeApc(PKAPC Apc, PKTHREAD Thread, PKKERNEL_ROUTINE KernelRoutine,
                     PKRUNDOWN_ROUTINE RundownRoutine, PKNORMAL_ROUTINE NormalRoutine, UCHAR ApcMode,
                     PVOID NormalContext) {
    Apc->Type = ApcObject;
    Apc->Thread = Thread;
    Apc->KernelRoutine = KernelRoutine;
    Apc->RundownRoutine = RundownRoutine;
    Apc->NormalRoutine = NormalRoutine;
    if (NormalRoutine) {
        Apc->ApcMode = ApcMode;
        Apc->NormalContext = NormalContext;
    } else {
        Apc->ApcMode = KernelMode;
        Apc->NormalContext = NULL;
    }
    Apc->Inserted = FALSE;
}

PLIST_ENTRY KeFlushQueueApc(PKTHREAD Thread, UCHAR ApcMode) {
    KIRQL OldIrql;
    PLIST_ENTRY First;
    PLIST_ENTRY Entry;

    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    First = Thread->ApcListHead[ApcMode].Flink;
    if (First == &Thread->ApcListHead[ApcMode]) {
        First = NULL;
    } else {
        // Removing the list head leaves a circular list of detached APCs.
        RemoveEntryList(&Thread->ApcListHead[ApcMode]);
        Entry = First;
        do {
            CONTAINING_RECORD(Entry, KAPC, ApcListEntry)->Inserted = FALSE;
            Entry = Entry->Flink;
        } while (Entry != First);
    }
    KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
    return First;
}

BOOLEAN KeInsertQueueApc(PKAPC Apc, PVOID SystemArgument1, PVOID SystemArgument2, LONG Increment) {
    KIRQL OldIrql;
    PKTHREAD Thread;
    BOOLEAN Inserted;

    ASSERT(Apc->Type == ApcObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    Thread = Apc->Thread;
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    if (Thread->ApcQueueable && !Apc->Inserted) {
        Apc->SystemArgument1 = SystemArgument1;
        Apc->SystemArgument2 = SystemArgument2;
        Apc->Inserted = TRUE;
        KiInsertQueueApc(Apc, Increment);
        Inserted = TRUE;
    } else {
        Inserted = FALSE;
    }
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Inserted;
}

BOOLEAN KeRemoveQueueApc(PKAPC Apc) {
    KIRQL OldIrql;
    PKTHREAD Thread;
    BOOLEAN Inserted;

    ASSERT(Apc->Type == ApcObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    Thread = Apc->Thread;
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Inserted = Apc->Inserted;
    if (Inserted) {
        PLIST_ENTRY Entry = &Apc->ApcListEntry;
        PLIST_ENTRY Next;
        PLIST_ENTRY Previous;

        Apc->Inserted = FALSE;
        Next = Entry->Flink;
        Previous = Entry->Blink;
        Previous->Flink = Next;
        Next->Blink = Previous;

        // The two links point to the list head when the last APC is removed.
        if (Previous == Next) {
            KiLockDispatcherDatabaseAtRaisedIrql();
            if (Apc->ApcMode == KernelMode) {
                Thread->KernelApcPending = FALSE;
            } else {
                Thread->UserApcPending = FALSE;
            }
            KiUnlockDispatcherDatabaseFromRaisedIrql();
        }
    }
    KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
    return Inserted;
}
