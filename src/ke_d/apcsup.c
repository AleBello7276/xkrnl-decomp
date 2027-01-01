#include "ke_d/apcsup.h"

#include <ke_d/spinlock.h>

enum { KernelMode = 0, UserMode = 1, Running = 2, Waiting = 5 };
enum { IRQL_UNEXPECTED_VALUE = 0xC8 };

void KiInsertQueueApc(PKAPC Apc, LONG Increment) {
    PKTHREAD Thread;
    UCHAR Mode;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PLIST_ENTRY Previous;
    PLIST_ENTRY Next;

    ASSERT(Apc->Inserted);
    Thread = Apc->Thread;
    Mode = Apc->ApcMode;
    if (Apc->NormalRoutine) {
        Head = &Thread->ApcListHead[Mode];
        Previous = Head->Blink;
        Apc->ApcListEntry.Flink = Head;
        Apc->ApcListEntry.Blink = Previous;
        Previous->Flink = &Apc->ApcListEntry;
        Head->Blink = &Apc->ApcListEntry;
    } else {
        // Special APCs precede normal APCs, preserving order within each group.
        Head = &Thread->ApcListHead[Mode];
        for (Entry = Head->Flink; Entry != Head; Entry = Entry->Flink) {
            if (CONTAINING_RECORD(Entry, KAPC, ApcListEntry)->NormalRoutine) {
                break;
            }
        }
        Previous = Entry->Blink;
        Next = Previous->Flink;
        Apc->ApcListEntry.Blink = Previous;
        Apc->ApcListEntry.Flink = Next;
        Next->Blink = &Apc->ApcListEntry;
        Previous->Flink = &Apc->ApcListEntry;
    }

    KiLockDispatcherDatabaseAtRaisedIrql();
    if (Mode == KernelMode) {
        Thread->KernelApcPending = TRUE;
        if (Thread->State == Running) {
            if (Thread->CurrentProcessor == GetKPCR->m_ProcessorNum) {
                GetKPCR->ApcInterruptPending = TRUE;
            } else {
                KiIpiSend(1u << Thread->CurrentProcessor, 1);
            }
        } else if (Thread->State == Waiting && Thread->WaitIrql == PASSIVE_LEVEL &&
                   (!Apc->NormalRoutine || (!Thread->KernelApcDisable && !Thread->KernelApcInProgress))) {
            KiUnwaitThread(Thread, STATUS_KERNEL_APC, Increment);
        }
    } else if (Thread->State == Waiting && Thread->WaitMode == UserMode && Thread->Alertable) {
        Thread->UserApcPending = TRUE;
        KiUnwaitThread(Thread, STATUS_USER_APC, Increment);
    }
    KiUnlockDispatcherDatabaseFromRaisedIrql();
}

void KiDeliverApc(void) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PKAPC Apc;
    PKKERNEL_ROUTINE KernelRoutine;
    PKNORMAL_ROUTINE NormalRoutine;
    PVOID NormalContext;
    PVOID Argument1;
    PVOID Argument2;

    KfAcquireSpinLock(&Thread->ApcQueueLock);
    Thread->KernelApcPending = FALSE;
    Head = &Thread->ApcListHead[KernelMode];
    while (((volatile LIST_ENTRY*)Head)->Flink != Head) {
        Entry = Head->Flink;
        Apc = CONTAINING_RECORD(Entry, KAPC, ApcListEntry);
        KernelRoutine = Apc->KernelRoutine;
        NormalRoutine = Apc->NormalRoutine;
        NormalContext = Apc->NormalContext;
        Argument1 = Apc->SystemArgument1;
        Argument2 = Apc->SystemArgument2;
        if (!NormalRoutine) {
            RemoveEntryList(Entry);
            Apc->Inserted = FALSE;
            KfReleaseSpinLock(&Thread->ApcQueueLock, APC_LEVEL);
            KernelRoutine(Apc, &NormalRoutine, &NormalContext, &Argument1, &Argument2);
            if (GetKPCR->m_currentIrql != APC_LEVEL) {
                KeBugCheckEx(IRQL_UNEXPECTED_VALUE, (GetKPCR->m_currentIrql << 16) | (APC_LEVEL << 8),
                             (ULONG_PTR)KernelRoutine, (ULONG_PTR)Apc, (ULONG_PTR)NormalRoutine);
            }
            KfAcquireSpinLock(&Thread->ApcQueueLock);
        } else {
            if (Thread->KernelApcInProgress || Thread->KernelApcDisable) {
                break;
            }
            RemoveEntryList(Entry);
            Apc->Inserted = FALSE;
            KfReleaseSpinLock(&Thread->ApcQueueLock, APC_LEVEL);
            KernelRoutine(Apc, &NormalRoutine, &NormalContext, &Argument1, &Argument2);
            if (GetKPCR->m_currentIrql != APC_LEVEL) {
                KeBugCheckEx(IRQL_UNEXPECTED_VALUE, (GetKPCR->m_currentIrql << 16) | (APC_LEVEL << 8) | 1,
                             (ULONG_PTR)KernelRoutine, (ULONG_PTR)Apc, (ULONG_PTR)NormalRoutine);
            }
            if (NormalRoutine) {
                Thread->KernelApcInProgress = TRUE;
                KfLowerIrql(PASSIVE_LEVEL);
                NormalRoutine(NormalContext, Argument1, Argument2);
                KfRaiseIrql(APC_LEVEL);
            }
            KfAcquireSpinLock(&Thread->ApcQueueLock);
            Thread->KernelApcInProgress = FALSE;
        }
    }
    KfReleaseSpinLock(&Thread->ApcQueueLock, APC_LEVEL);
}

void KiDeliverUserApc(void) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    KIRQL OldIrql;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PKAPC Apc;
    PKKERNEL_ROUTINE KernelRoutine;
    PKNORMAL_ROUTINE NormalRoutine;
    PVOID NormalContext;
    PVOID Argument1;
    PVOID Argument2;

    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Thread->UserApcPending = FALSE;
    Head = &Thread->ApcListHead[UserMode];
    while (((volatile LIST_ENTRY*)Head)->Flink != Head) {
        Entry = Head->Flink;
        Apc = CONTAINING_RECORD(Entry, KAPC, ApcListEntry);
        KernelRoutine = Apc->KernelRoutine;
        NormalRoutine = Apc->NormalRoutine;
        NormalContext = Apc->NormalContext;
        Argument1 = Apc->SystemArgument1;
        Argument2 = Apc->SystemArgument2;
        RemoveEntryList(Entry);
        Apc->Inserted = FALSE;
        KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
        KernelRoutine(Apc, &NormalRoutine, &NormalContext, &Argument1, &Argument2);
        if (GetKPCR->m_currentIrql != OldIrql) {
            KeBugCheckEx(IRQL_UNEXPECTED_VALUE, (GetKPCR->m_currentIrql << 16) | (OldIrql << 8) | 1,
                         (ULONG_PTR)KernelRoutine, (ULONG_PTR)Apc, (ULONG_PTR)NormalRoutine);
        }
        if (NormalRoutine) {
            NormalRoutine(NormalContext, Argument1, Argument2);
        }
        OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    }
    KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
}
