#include "ke_d/thredsup.h"

#include <ke_d/eventobj.h>
#include <ke_d/spinlock.h>
#include <ke_d/wait.h>
#include <ob_d/ob.h>
#include <ob_d/obthread.h>

enum { Ready = 1, Running = 2, Standby = 3, DeferredReady = 6 };

void ExTerminateThread(NTSTATUS Status);
void KiFlushFpuContextThread(PKTHREAD Thread);
void KiFlushVpuContextThread(PKTHREAD Thread);
extern KEVENT KiTitleProcessTerminateEvent;
void MmDeleteKernelStack(PVOID StackBase, PVOID StackLimit);
extern KPROCESS KeTitleProcess;
extern KPROCESS KeSystemProcess;

void KiInsertReadyList(PKTHREAD Thread, ULONG Head) {
    PKPRCB Prcb = Thread->CurrentPrcb;
    LONG Priority = Thread->Priority;
    PLIST_ENTRY Link;

    Thread->State = Ready;
    if (Head) {
        PLIST_ENTRY List = &Prcb->DispatcherReadyListHead[Priority];
        Link = List->Flink;
        Thread->WaitListEntry.Blink = List;
        Thread->WaitListEntry.Flink = Link;
        Link->Blink = &Thread->WaitListEntry;
        List->Flink = &Thread->WaitListEntry;
    } else {
        PLIST_ENTRY List = &Prcb->DispatcherReadyListHead[Priority];
        Link = List->Blink;
        Thread->WaitListEntry.Flink = List;
        Thread->WaitListEntry.Blink = Link;
        Link->Flink = &Thread->WaitListEntry;
        List->Blink = &Thread->WaitListEntry;
    }
    Prcb->ReadySummary |= 1UL << Priority;
}

void KiQueueReadyThread(PKTHREAD Thread) {
    PKPRCB Prcb = &GetKPCR->Prcb;
    BOOLEAN Preempted;

    // A processor change defers insertion until the thread has been migrated.
    if (Thread->TargetPrcb == Prcb) {
        Preempted = Thread->Preempted;
        Thread->Preempted = FALSE;
        KiInsertReadyList(Thread, Preempted);
    } else {
        Thread->State = DeferredReady;
        Thread->WaitListEntry.Flink = GetKPCR->Prcb.DeferredReadyListHead;
        GetKPCR->Prcb.DeferredReadyListHead = &Thread->WaitListEntry;
        GetKPCR->DispatchInterruptPending = DISPATCH_LEVEL;
    }
}

void KiSuspendThread(PVOID Context, PVOID Argument1, PVOID Argument2) {
    KeWaitForSingleObject(&GetKPCR->CurrentThread->SuspendSemaphore, 2, 0, FALSE, NULL);
}

void KiThreadReaper(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PKPRCB Prcb = &GetKPCR->Prcb;
    PKTHREAD Thread;
    PLIST_ENTRY Entry;

    KiLockDispatcherDatabaseAtRaisedIrql();
    while ((Entry = Prcb->ThreadReaperListHead.Flink) != &Prcb->ThreadReaperListHead) {
        RemoveEntryList(Entry);
        Thread = CONTAINING_RECORD(Entry, KTHREAD, WaitListEntry);
        --Thread->Process->ThreadCount;
        KiUnlockDispatcherDatabaseFromRaisedIrql();
        ObFreeThreadId(Thread);
        if (!Thread->Terminating) {
            MmDeleteKernelStack(Thread->InitialStack, Thread->StackLimit);
        }
        ObDereferenceObject(Thread);
        KiLockDispatcherDatabaseAtRaisedIrql();
    }
    if (KeTitleProcess.Terminating && !KeTitleProcess.ThreadCount) {
        KiTitleProcessTerminateEvent.Header.SignalState = 1;
        if (KiTitleProcessTerminateEvent.Header.WaitListHead.Flink !=
            &KiTitleProcessTerminateEvent.Header.WaitListHead) {
            KiWaitTest(&KiTitleProcessTerminateEvent, 1);
        }
    }
    KiUnlockDispatcherDatabase(DISPATCH_LEVEL);
}

PKTHREAD KiFindReadyThread(PKPRCB Prcb, ULONG MinimumPriority) {
    ULONG Set;
    ULONG Priority;
    PKTHREAD Thread;
    PLIST_ENTRY Next;
    PLIST_ENTRY Previous;

    Set = Prcb->ReadySummary & Prcb->PriorityMask & ~((1UL << MinimumPriority) - 1);
    if (Set) {
        // The highest eligible priority owns the next FIFO entry.
        Priority = 31 - _CountLeadingZeros(Set);
        Thread = CONTAINING_RECORD(Prcb->DispatcherReadyListHead[Priority].Flink, KTHREAD, WaitListEntry);
        Next = Thread->WaitListEntry.Flink;
        Previous = Thread->WaitListEntry.Blink;
        Previous->Flink = Next;
        Next->Blink = Previous;
        if (Previous == Next) {
            Prcb->ReadySummary &= ~(1UL << Priority);
        }
        return Thread;
    }
    return NULL;
}

static __forceinline void KiScheduleThread(PKPRCB Prcb, PKTHREAD Thread) {
    Thread->State = Standby;
    Prcb->NextThread = Thread;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
    if (Thread->CurrentProcessor != GetKPCR->Prcb.Number) {
        KiIpiSend(1UL << Thread->CurrentProcessor, DISPATCH_LEVEL);
    }
}

void KiReadyThread(PKTHREAD Thread) {
    PKPRCB Prcb;
    PKTHREAD Next;
    BOOLEAN Preempted;
    LONG Priority;

    Prcb = Thread->CurrentPrcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
    Priority = Thread->Priority;
    Preempted = Thread->Preempted;
    Thread->Preempted = FALSE;
    if (Prcb->PriorityMask & (1UL << Priority)) {
        if (Prcb->IdleSchedule) {
            Prcb->IdleSchedule = NULL;
            KiScheduleThread(Prcb, Thread);
            return;
        }
        Next = Prcb->NextThread;
        if (Next) {
            if (Priority > Next->Priority) {
                Thread->State = Standby;
                Prcb->NextThread = Thread;
                KiInsertReadyList(Next, TRUE);
                goto Unlock;
            }
        } else {
            Next = Prcb->CurrentThread;
            if (Priority > Next->Priority) {
                Next->Preempted = TRUE;
                KiScheduleThread(Prcb, Thread);
                return;
            }
        }
    }
    KiInsertReadyList(Thread, Preempted);
Unlock:
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
}

PKTHREAD KiSelectNextThread(PKPRCB Prcb) {
    PKTHREAD Thread = KiFindReadyThread(Prcb, 0);

    if (Thread == NULL) {
        Thread = Prcb->IdleThread;
        Prcb->IdleSchedule = Thread;
    }
    return Thread;
}

void KiSetPriorityThread(PKTHREAD Thread, LONG Priority) {
    LONG OldPriority;
    PKPRCB Prcb;
    PKTHREAD Next;
    ULONG Enabled;
    PLIST_ENTRY Entry;
    PLIST_ENTRY Forward;
    PLIST_ENTRY Backward;

    ASSERT(Priority <= 31);
    OldPriority = Thread->Priority;
    Prcb = Thread->CurrentPrcb;
    if (OldPriority == Priority) {
        return;
    }
    Thread->Priority = (UCHAR)Priority;
    Enabled = (Prcb->PriorityMask & (1UL << Priority)) != 0;
    switch (Thread->State) {
    case Standby:
        if (!Enabled) {
            KiInsertReadyList(Thread, TRUE);
            Next = KiSelectNextThread(Prcb);
            Next->State = Standby;
            Prcb->NextThread = Next;
        } else if (Priority < OldPriority) {
            Next = KiFindReadyThread(Prcb, Priority);
            if (Next) {
                Next->State = Standby;
                Prcb->NextThread = Next;
                KiInsertReadyList(Thread, TRUE);
            }
        }
        break;
    case Running:
        if (!Prcb->NextThread) {
            if (!Enabled) {
                Next = KiSelectNextThread(Prcb);
                Next->State = Standby;
                Prcb->NextThread = Next;
            } else if (Priority < OldPriority) {
                Next = KiFindReadyThread(Prcb, Priority);
                if (Next) {
                    Next->State = Standby;
                    Prcb->NextThread = Next;
                }
            }
        }
        break;
    case Ready:
        Entry = &Thread->WaitListEntry;
        Forward = Entry->Flink;
        Backward = Entry->Blink;
        Backward->Flink = Forward;
        Forward->Blink = Backward;
        if (Backward == Forward) {
            Prcb->ReadySummary &= ~(1UL << OldPriority);
        }
        Thread->State = DeferredReady;
        Entry->Flink = GetKPCR->Prcb.DeferredReadyListHead;
        GetKPCR->Prcb.DeferredReadyListHead = Entry;
        break;
    }
}

void KiSwitchProcessorThread(PKTHREAD Thread) {
    PKPRCB Prcb = &GetKPCR->Prcb;
    PKTHREAD Next;
    UCHAR State;
    PLIST_ENTRY Forward;
    PLIST_ENTRY Backward;

    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
    ASSERT(Thread->CurrentPrcb == Prcb);
    State = Thread->State;
    if (State != Running) {
        if (GetKPCR->FpuOwner == Thread) {
            KiFlushFpuContextThread(Thread);
        }
        if (GetKPCR->VmxOwner == Thread) {
            KiFlushVpuContextThread(Thread);
        }
    }
    switch (State) {
    case Ready:
        Forward = Thread->WaitListEntry.Flink;
        Backward = Thread->WaitListEntry.Blink;
        Backward->Flink = Forward;
        Forward->Blink = Backward;
        if (Backward == Forward) {
            Prcb->ReadySummary &= ~(1UL << Thread->Priority);
        }
        break;
    case Standby:
        Next = KiSelectNextThread(Prcb);
        Next->State = Standby;
        Prcb->NextThread = Next;
        break;
    case Running:
        if (!Prcb->NextThread) {
            Next = KiSelectNextThread(Prcb);
            Next->State = Standby;
            Prcb->NextThread = Next;
            GetKPCR->DispatchInterruptPending = DISPATCH_LEVEL;
        }
        goto Unlock;
    default:
        Thread->CurrentProcessor = Thread->TargetPrcb->Number;
        Thread->CurrentPrcb = Thread->TargetPrcb;
    Unlock:
        ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
        KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
        return;
    }

    Thread->CurrentProcessor = Thread->TargetPrcb->Number;
    Thread->CurrentPrcb = Thread->TargetPrcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
    KiReadyThread(Thread);
}

void KiSwitchProcessorThreadScanProcess(PKPROCESS Process) {
    PLIST_ENTRY Entry;
    PKTHREAD Thread;
    PKPRCB Prcb;

    KeAcquireSpinLockAtRaisedIrql(&Process->ThreadListLock);
    KiLockDispatcherDatabaseAtRaisedIrql();
    Prcb = &GetKPCR->Prcb;
    Entry = Process->ThreadListHead.Flink;
    while (Entry != &Process->ThreadListHead) {
        Thread = CONTAINING_RECORD(Entry, KTHREAD, ThreadListEntry);
        if (Thread->CurrentPrcb == Prcb && Thread->TargetPrcb != Prcb && Thread->State != DeferredReady) {
            KiSwitchProcessorThread(Thread);
        }
        Entry = Thread->ThreadListEntry.Flink;
    }
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KeReleaseSpinLockFromRaisedIrql(&Process->ThreadListLock);
}

void KiSwitchProcessorThreadScan(void) {
    KiSwitchProcessorThreadScanProcess(&KeTitleProcess);
    KiSwitchProcessorThreadScanProcess(&KeSystemProcess);
}

void KiTerminateAsyncThread(PKAPC Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* NormalContext,
                            PVOID* Argument1, PVOID* Argument2) {
    KIRQL OldIrql;
    PKTHREAD Thread;

    ASSERT(GetKPCR->m_currentIrql == APC_LEVEL);
    Thread = GetKPCR->CurrentThread;
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    if (Thread->SuspendCount) {
        Thread->SuspendCount = 0;
        KiLockDispatcherDatabaseAtRaisedIrql();
        Thread->SuspendSemaphore.Header.SignalState++;
        KiWaitTest(&Thread->SuspendSemaphore, 0);
        KiUnlockDispatcherDatabaseFromRaisedIrql();
    }
    Thread->Terminating = TRUE;
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    if (!Thread->ReservedBE) {
        ExTerminateThread(STATUS_SUCCESS);
    }
}

void KiProcessDeferredReadyList(ULONG DispatcherLocked) {
    PKPRCB Prcb;
    PLIST_ENTRY Entry;
    PKTHREAD Thread;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    if (!DispatcherLocked) {
        KiLockDispatcherDatabaseAtRaisedIrql();
    }
    Prcb = &GetKPCR->Prcb;
    Entry = Prcb->DeferredReadyListHead;
    Prcb->DeferredReadyListHead = NULL;
    while (Entry) {
        Thread = CONTAINING_RECORD(Entry, KTHREAD, WaitListEntry);
        Entry = Entry->Flink;
        ASSERT(Thread->State == DeferredReady);
        if (Thread->CurrentPrcb == Prcb && Thread->TargetPrcb != Prcb) {
            KiSwitchProcessorThread(Thread);
        }
        KiReadyThread(Thread);
    }
    if (!DispatcherLocked) {
        KiUnlockDispatcherDatabaseFromRaisedIrql();
    }
}
