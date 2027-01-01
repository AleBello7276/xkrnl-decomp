#include "ke_d/thredobj.h"

#include <ke_d/apcsup.h>
#include <ke_d/apcobj.h>
#include <ke_d/mutntobj.h>
#include <ke_d/semphobj.h>
#include <ke_d/spinlock.h>
#include <ke_d/thredini.h>
#include <ke_d/thredsup.h>
#include <ke_d/timerobj.h>

enum { ThreadObject = 6, Initialized = 0, Waiting = 5, WaitAny = 1 };
enum { KernelMode = 0, UserMode = 1, LowRealtimePriority = 18 };

void KiApcNormalRoutineNop(PVOID Context, PVOID Argument1, PVOID Argument2);
int abs(int Value);

static __forceinline void KiCheckThread(PKTHREAD Thread) {
    ASSERT(Thread->Header.Type == ThreadObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
}

static __forceinline void KiLockThreadPrcb(PKTHREAD Thread) {
    PKPRCB Prcb = Thread->CurrentPrcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
}

static __forceinline void KiUnlockThreadPrcb(PKTHREAD Thread) {
    PKPRCB Prcb = Thread->CurrentPrcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
}

static __forceinline LONG KiBasePriorityIncrement(PKTHREAD Thread) {
    LONG Increment = Thread->BasePriority - Thread->BasePriorityClass;
    if (Thread->Saturation) {
        Increment = Thread->Saturation * 16;
    }
    return Increment;
}

LONG KeQueryBasePriorityThread(PKTHREAD Thread) {
    KIRQL OldIrql;
    LONG Increment;

    KiCheckThread(Thread);
    OldIrql = KfLockDispatcherDatabase();
    Increment = KiBasePriorityIncrement(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
    return Increment;
}

void KeReadyThread(PKTHREAD Thread) {
    KIRQL OldIrql;

    KiCheckThread(Thread);
    OldIrql = KfLockDispatcherDatabase();
    KiReadyThread(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
}

void KeRundownThread(void) {
    KIRQL OldIrql;
    PKTHREAD Thread;
    PKMUTANT Mutant;

    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    Thread = GetKPCR->CurrentThread;
    OldIrql = KfLockDispatcherDatabase();
    while (Thread->MutantListHead.Flink != &Thread->MutantListHead) {
        Mutant = CONTAINING_RECORD(Thread->MutantListHead.Flink, KMUTANT, MutantListEntry);
        RemoveEntryList(&Mutant->MutantListEntry);
        Mutant->Header.SignalState = 1;
        Mutant->Abandoned = TRUE;
        Mutant->OwnerThread = NULL;
        if (Mutant->Header.WaitListHead.Flink != &Mutant->Header.WaitListHead) {
            KiWaitTest(Mutant, 1);
        }
    }
    KiUnlockDispatcherDatabase(OldIrql);
}

NTSTATUS KeInitializeThread(PKTHREAD Thread, PVOID StackBase, ULONG StackSize, ULONG TlsSize,
                            PVOID SystemRoutine, PVOID StartRoutine, PVOID StartContext, PKPROCESS Process) {
    PKPRCB Prcb;
    KIRQL OldIrql;
    NTSTATUS Status;
    PLIST_ENTRY Tail;
    PLIST_ENTRY Head;
    PKTIMER Timer;
    UCHAR Priority;
    PKWAIT_BLOCK WaitBlock;

    Thread->Header.Type = ThreadObject;
    InitializeListHead(&Thread->Header.WaitListHead);
    InitializeListHead(&Thread->MutantListHead);
    InitializeListHead(&Thread->ApcListHead[KernelMode]);
    InitializeListHead(&Thread->ApcListHead[UserMode]);
    Thread->ProcessType = Thread->BaseProcessType = Process->ProcessType;
    Thread->Process = Process;
    Thread->ApcQueueable = TRUE;

    // The same no-op routine serves as a kernel APC callback and a normal APC callback.
    KeInitializeApc(&Thread->SuspendApc, Thread, (PKKERNEL_ROUTINE)KiApcNormalRoutineNop, NULL,
                    KiSuspendThread, KernelMode, NULL);
    KeInitializeSemaphore(&Thread->SuspendSemaphore, 0, 2);
    KeInitializeApc(&Thread->TerminateApc, Thread, KiTerminateAsyncThread, NULL,
                    KiApcNormalRoutineNop, KernelMode, NULL);

    Timer = &Thread->Timer;
    KeInitializeTimerEx(Timer, NotificationTimer, Thread->BaseProcessType);
    WaitBlock = &Thread->TimerWaitBlock;
    WaitBlock->Object = Timer;
    WaitBlock->WaitType = WaitAny;
    WaitBlock->Thread = Thread;
    WaitBlock->WaitListEntry.Flink = &Timer->Header.WaitListHead;
    WaitBlock->WaitKey = STATUS_TIMEOUT;
    WaitBlock->WaitListEntry.Blink = &Timer->Header.WaitListHead;

    Thread->InitialStack = StackBase;
    Thread->StackBase = StackBase;
    Thread->StackLimit = (UCHAR*)StackBase - StackSize;
    KiInitializeContextThread(Thread, SystemRoutine, StartRoutine, StartContext);

    Thread->MinimumPriority = Process->MinimumPriority;
    Priority = Process->BasePriority;
    Thread->BasePriorityClass = Priority;
    Thread->MaximumPriority = Process->MaximumPriority;
    Thread->Priority = Thread->BasePriority = Priority;
    Thread->Quantum = Process->ThreadQuantum;
    Thread->State = Initialized;
    Prcb = &GetKPCR->Prcb;
    Thread->CurrentProcessor = Prcb->Number;
    Thread->CurrentPrcb = Prcb;
    Thread->TargetPrcb = Prcb;

    if (TlsSize) {
        // TlsData points just past the slots because indices count backwards.
        assert(TlsSize >= (Process->TlsSlotBytes & ~(sizeof(PVOID) - 1)));
        Thread->TlsData = &Thread->TlsSlots[Process->TlsSlotBytes / sizeof(PVOID)];
        ASSERT(((ULONG_PTR)Thread->TlsData & 15) == 0);
    }

    Status = STATUS_SUCCESS;
    OldIrql = KfAcquireSpinLock(&Process->ThreadListLock);
    KiLockDispatcherDatabaseAtRaisedIrql();
    if (!Process->Terminating) {
        Head = &Process->ThreadListHead;
        Tail = Head->Blink;
        Thread->ThreadListEntry.Flink = Head;
        Thread->ThreadListEntry.Blink = Tail;
        Tail->Flink = &Thread->ThreadListEntry;
        Head->Blink = &Thread->ThreadListEntry;
        ++Process->ThreadCount;
    } else {
        Status = STATUS_PROCESS_IS_TERMINATING;
    }
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KfReleaseSpinLock(&Process->ThreadListLock, OldIrql);
    return Status;
}

static __forceinline BOOLEAN KiAlertThread(PKTHREAD Thread, UCHAR Mode) {
    BOOLEAN Alerted = Thread->Alerted[Mode];

    if (!Alerted) {
        if (Thread->State == Waiting && Thread->Alertable && Mode <= Thread->WaitMode) {
            KiUnwaitThread(Thread, STATUS_ALERTED, 2);
        } else {
            Thread->Alerted[Mode] = TRUE;
        }
    }
    return Alerted;
}

BOOLEAN KeAlertThread(PKTHREAD Thread, UCHAR Mode) {
    KIRQL OldIrql;
    BOOLEAN Alerted;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    KiLockDispatcherDatabaseAtRaisedIrql();
    Alerted = KiAlertThread(Thread, Mode);
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Alerted;
}

ULONG KeAlertResumeThread(PKTHREAD Thread) {
    KIRQL OldIrql;
    ULONG Count;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    KiLockDispatcherDatabaseAtRaisedIrql();
    KiAlertThread(Thread, KernelMode);
    Count = Thread->SuspendCount;
    if (Count && --Thread->SuspendCount == 0) {
        Thread->SuspendSemaphore.Header.SignalState++;
        KiWaitTest(&Thread->SuspendSemaphore, 0);
    }
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Count;
}

void KeBoostPriorityThread(PKTHREAD Thread, LONG Increment) {
    KIRQL OldIrql;
    LONG Priority;

    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    KiLockThreadPrcb(Thread);
    if (Thread->Priority < LowRealtimePriority && !Thread->PriorityDecrement) {
        Priority = Thread->BasePriority + Increment;
        if (Priority > Thread->Priority) {
            if (Priority > Thread->MaximumPriority) {
                Priority = Thread->MaximumPriority;
            }
            Thread->Quantum = Thread->Process->ThreadQuantum;
            KiSetPriorityThread(Thread, Priority);
        }
    }
    KiUnlockThreadPrcb(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
}

ULONG KeForceResumeThread(PKTHREAD Thread) {
    KIRQL OldIrql;
    ULONG Count;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Count = Thread->SuspendCount;
    if (Count) {
        Thread->SuspendCount = 0;
        KiLockDispatcherDatabaseAtRaisedIrql();
        Thread->SuspendSemaphore.Header.SignalState++;
        KiWaitTest(&Thread->SuspendSemaphore, 0);
        KiUnlockDispatcherDatabaseFromRaisedIrql();
    }
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Count;
}

ULONG KeResumeThread(PKTHREAD Thread) {
    KIRQL OldIrql;
    ULONG Count;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Count = Thread->SuspendCount;
    if (Count && --Thread->SuspendCount == 0) {
        KiLockDispatcherDatabaseAtRaisedIrql();
        Thread->SuspendSemaphore.Header.SignalState++;
        KiWaitTest(&Thread->SuspendSemaphore, 0);
        KiUnlockDispatcherDatabaseFromRaisedIrql();
    }
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Count;
}

BOOLEAN KeSetApcQueueableThread(PKTHREAD Thread, BOOLEAN Queueable) {
    KIRQL OldIrql;
    BOOLEAN Previous;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Previous = Thread->ApcQueueable;
    Thread->ApcQueueable = Queueable;
    KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
    return Previous;
}

LONG KeSetBasePriorityThread(PKTHREAD Thread, LONG Increment) {
    KIRQL OldIrql;
    LONG Previous;
    LONG Base;
    LONG Priority;

    KiCheckThread(Thread);
    OldIrql = KfLockDispatcherDatabase();
    KiLockThreadPrcb(Thread);
    Previous = KiBasePriorityIncrement(Thread);
    Thread->Saturation = 0;
    // Preserve the signed saturation marker even when the priority is clamped.
    if (abs(Increment) >= 16) {
        Thread->Saturation = Increment > 0 ? 1 : -1;
    }
    Base = Thread->BasePriorityClass + Increment;
    if (Base > Thread->MaximumPriority) {
        Base = Thread->MaximumPriority;
    } else if (Base < Thread->MinimumPriority) {
        Base = Thread->MinimumPriority;
    }
    if (Thread->Saturation) {
        Priority = Base;
    } else {
        Priority = Thread->Priority - Thread->PriorityDecrement - Thread->BasePriority + Base;
        if (Priority > Thread->MaximumPriority) {
            Priority = Thread->MaximumPriority;
        }
    }
    Thread->BasePriority = (UCHAR)Base;
    Thread->PriorityDecrement = 0;
    if (Priority != Thread->Priority) {
        Thread->Quantum = Thread->Process->ThreadQuantum;
        KiSetPriorityThread(Thread, Priority);
    }
    KiUnlockThreadPrcb(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
    return Previous;
}

BOOLEAN KeSetDisableBoostThread(PKTHREAD Thread, ULONG DisableBoost) {
    KIRQL OldIrql;
    BOOLEAN Previous;

    KiCheckThread(Thread);
    OldIrql = KfLockDispatcherDatabase();
    KiLockThreadPrcb(Thread);
    Previous = Thread->DisableBoost;
    Thread->DisableBoost = (BOOLEAN)DisableBoost;
    KiUnlockThreadPrcb(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
    return Previous;
}

void KeSetPriorityClassThread(PKTHREAD Thread, BOOLEAN Title) {
    KIRQL OldIrql;
    LONG Base;
    LONG Delta;

    KiCheckThread(Thread);
    OldIrql = KfLockDispatcherDatabase();
    KiLockThreadPrcb(Thread);
    // This assertion reloads BasePriorityClass before computing the class change.
    assert(Thread->BasePriorityClass == 13 || Thread->BasePriorityClass == 5);
    Base = Title ? 13 : 5;
    Delta = Base - Thread->BasePriorityClass;
    if (Delta) {
        Thread->BasePriorityClass = (UCHAR)Base;
        Thread->MinimumPriority += Delta;
        Thread->BasePriority += Delta;
        Thread->MaximumPriority += Delta;
        if (Thread->Priority < LowRealtimePriority) {
            Thread->PriorityDecrement = 0;
            Thread->Quantum = Thread->Process->ThreadQuantum;
            KiSetPriorityThread(Thread, Thread->BasePriority);
        }
    }
    KiUnlockThreadPrcb(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
}

LONG KeSetPriorityThread(PKTHREAD Thread, LONG Priority) {
    KIRQL OldIrql;
    LONG Previous;

    KiCheckThread(Thread);
    ASSERT((Priority != 0 || Thread->BasePriority == 0) && Priority <= 31);
    OldIrql = KfLockDispatcherDatabase();
    KiLockThreadPrcb(Thread);
    Previous = Thread->Priority;
    Thread->Quantum = Thread->Process->ThreadQuantum;
    Thread->PriorityDecrement = 0;
    KiSetPriorityThread(Thread, Priority);
    KiUnlockThreadPrcb(Thread);
    KiUnlockDispatcherDatabase(OldIrql);
    return Previous;
}

ULONG KeSuspendThread(PKTHREAD Thread) {
    KIRQL OldIrql;
    ULONG Count;

    KiCheckThread(Thread);
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Count = Thread->SuspendCount;
    if (Count == 127) {
        KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
        RtlRaiseStatus(STATUS_SUSPEND_COUNT_EXCEEDED);
    }
    if (Thread->ApcQueueable && !Thread->Terminating) {
        ++Thread->SuspendCount;
        if (!Count) {
            if (!Thread->SuspendApc.Inserted) {
                Thread->SuspendApc.Inserted = TRUE;
                KiInsertQueueApc(&Thread->SuspendApc, 0);
            } else {
                KiLockDispatcherDatabaseAtRaisedIrql();
                --Thread->SuspendSemaphore.Header.SignalState;
                KiUnlockDispatcherDatabaseFromRaisedIrql();
            }
        }
    }
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Thread->ApcQueueLock);
    return Count;
}

BOOLEAN KeTestAlertThread(UCHAR Mode) {
    KIRQL OldIrql;
    PKTHREAD Thread;
    BOOLEAN Alerted;

    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    Thread = GetKPCR->CurrentThread;
    OldIrql = KfAcquireSpinLock(&Thread->ApcQueueLock);
    Alerted = Thread->Alerted[Mode];
    if (Alerted) {
        Thread->Alerted[Mode] = FALSE;
    } else if (Mode == UserMode && Thread->ApcListHead[UserMode].Flink != &Thread->ApcListHead[UserMode]) {
        Thread->UserApcPending = TRUE;
    }
    KfReleaseSpinLock(&Thread->ApcQueueLock, OldIrql);
    return Alerted;
}
