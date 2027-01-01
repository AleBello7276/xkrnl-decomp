#include "ke_d/wait.h"

#include <ke_d/apcsup.h>
#include <init/kdataseg.h>
#include <ke_d/queueobj.h>
#include <ke_d/spinlock.h>
#include <ke_d/thredsup.h>
#include <ke_d/waitsup.h>
#include <ke_d/yield.h>

enum { WaitAll = 0, WaitAny = 1, DelayExecution = 1, Standby = 3, Waiting = 5 };
enum { MutantObject = 2, QueueObject = 4, SemaphoreObject = 5 };
enum { LOW_REALTIME_PRIORITY = 18, WAIT_QUANTUM_DECREMENT = 10 };

PLARGE_INTEGER KiComputeWaitInterval(PLARGE_INTEGER OriginalTime, PLARGE_INTEGER DueTime,
                                     PLARGE_INTEGER NewTime) {
    if (OriginalTime->QuadPart >= 0) {
        return OriginalTime;
    }
    NewTime->QuadPart = KeTimeStampBundle.InterruptTime.QuadPart - DueTime->QuadPart;
    return NewTime;
}

void KiAdjustQuantumThread(PKTHREAD Thread) {
    PKPRCB Prcb = &GetKPCR->Prcb;
    PKTHREAD NextThread;
    LONG Priority;
    KIRQL OldIrql;

    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
    if (Thread->Priority < LOW_REALTIME_PRIORITY && Thread->BasePriority < Thread->MaximumPriority) {
        Thread->Quantum -= WAIT_QUANTUM_DECREMENT;
        if (Thread->Quantum <= 0) {
            Thread->Quantum = Thread->Process->ThreadQuantum;
            Priority = Thread->Priority - Thread->PriorityDecrement - 1;
            if (Priority < Thread->BasePriority) {
                Priority = Thread->BasePriority;
            }
            Thread->Priority = (UCHAR)Priority;
            Thread->PriorityDecrement = 0;
            if (Prcb->NextThread == NULL) {
                NextThread = KiFindReadyThread(Prcb, Priority);
                if (NextThread != NULL) {
                    NextThread->State = Standby;
                    Prcb->NextThread = NextThread;
                }
            } else {
                Thread->Preempted = FALSE;
            }
        }
    }
    OldIrql = Thread->WaitIrql;
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KiReleaseSpinLockAndExitDispatcher(OldIrql, &Prcb->PrcbLock);
}

static __forceinline void KiStartWait(PKTHREAD Thread) {
    if (Thread->WaitNext) {
        Thread->WaitNext = FALSE;
    } else {
        Thread->WaitIrql = KfLockDispatcherDatabase();
    }
}

// The caller still holds the dispatcher lock on the Alerted path.
#define KiCheckAlert(Thread, WaitMode, Alertable, Status)                                                    \
    do {                                                                                                     \
        if (Alertable) {                                                                                     \
            if (Thread->Alerted[WaitMode]) {                                                                 \
                Thread->Alerted[WaitMode] = FALSE;                                                           \
                Status = STATUS_ALERTED;                                                                     \
                goto Alerted;                                                                                \
            }                                                                                                \
            if (WaitMode && Thread->ApcListHead[1].Flink != &Thread->ApcListHead[1]) {                       \
                Thread->UserApcPending = TRUE;                                                               \
                Status = STATUS_USER_APC;                                                                    \
                goto Alerted;                                                                                \
            }                                                                                                \
            if (Thread->Alerted[0]) {                                                                        \
                Thread->Alerted[0] = FALSE;                                                                  \
                Status = STATUS_ALERTED;                                                                     \
                goto Alerted;                                                                                \
            }                                                                                                \
        } else if (WaitMode && Thread->UserApcPending) {                                                     \
            Status = STATUS_USER_APC;                                                                        \
            goto Alerted;                                                                                    \
        }                                                                                                    \
    } while (0)

static __forceinline NTSTATUS KiBlockForWait(PKTHREAD Thread, UCHAR WaitMode, BOOLEAN Alertable,
                                             ULONG WaitReason) {
    NTSTATUS Status;

    if (Thread->Queue != NULL) {
        KiActivateWaiterQueue(Thread->Queue);
    }
    Thread->Alertable = Alertable;
    Thread->WaitMode = WaitMode;
    Thread->WaitReason = (UCHAR)WaitReason;
    Thread->State = Waiting;
    ASSERT(Thread->WaitIrql <= DISPATCH_LEVEL);
    Status = KiSwapWaitingThread();
    if (Status == STATUS_USER_APC) {
        KiDeliverUserApc();
    }
    return Status;
}

NTSTATUS KeDelayExecutionThread(UCHAR WaitMode, BOOLEAN Alertable, PLARGE_INTEGER Interval) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    PLARGE_INTEGER OriginalTime;
    LARGE_INTEGER DueTime;
    LARGE_INTEGER NewTime;
    PKWAIT_BLOCK WaitBlock;
    PKTIMER Timer;
    NTSTATUS Status;

    KiStartWait(Thread);
    OriginalTime = Interval;
    for (;;) {
        if (Thread->KernelApcPending && Thread->WaitIrql < APC_LEVEL) {
            KiUnlockDispatcherDatabase(Thread->WaitIrql);
        } else {
            KiCheckAlert(Thread, WaitMode, Alertable, Status);
            Thread->WaitStatus = STATUS_SUCCESS;
            WaitBlock = &Thread->TimerWaitBlock;
            Timer = &Thread->Timer;
            Thread->WaitBlockList = WaitBlock;
            WaitBlock->NextWaitBlock = WaitBlock;
            Timer->Header.WaitListHead.Flink = &WaitBlock->WaitListEntry;
            Timer->Header.WaitListHead.Blink = &WaitBlock->WaitListEntry;
            if (!KiInsertTreeTimer(Timer, Interval->QuadPart)) {
                if (Interval->QuadPart == 0) {
                    KiUnlockDispatcherDatabase(Thread->WaitIrql);
                    return NtYieldExecution();
                }
                KiUnlockDispatcherDatabaseFromRaisedIrql();
                KiAdjustQuantumThread(Thread);
                return STATUS_SUCCESS;
            }
            DueTime.QuadPart = Timer->DueTime.QuadPart;
            Status = KiBlockForWait(Thread, WaitMode, Alertable, DelayExecution);
            if (Status != STATUS_KERNEL_APC) {
                break;
            }
            Interval = KiComputeWaitInterval(OriginalTime, &DueTime, &NewTime);
        }
        Thread->WaitIrql = KfLockDispatcherDatabase();
    }
    if (Status == STATUS_TIMEOUT) {
        Status = STATUS_SUCCESS;
    }
    goto Done;

Alerted:
    KiUnlockDispatcherDatabase(Thread->WaitIrql);
    if (Status == STATUS_USER_APC) {
        KiDeliverUserApc();
    }

Done:
    return Status;
}

static __forceinline void KiAssertWaitableObject(volatile DISPATCHER_HEADER* Object) {
    ASSERT(Object->Type != QueueObject);
}

static __forceinline void KiSatisfyObject(DISPATCHER_HEADER* Object) {
    if ((Object->Type & 7) == 1) {
        Object->SignalState = 0;
    } else if (Object->Type == SemaphoreObject) {
        --Object->SignalState;
    }
}

// The compiler currently exchanges r16 and r17 for the mutant limit and the timestamp base.
NTSTATUS KeWaitForMultipleObjects(ULONG Count, PVOID* Objects, LONG WaitType, ULONG WaitReason,
                                  UCHAR WaitMode, BOOLEAN Alertable, PLARGE_INTEGER Timeout,
                                  PKWAIT_BLOCK WaitBlockArray) {
    PKTHREAD Thread;
    PLARGE_INTEGER OriginalTime;
    LARGE_INTEGER DueTime;
    LARGE_INTEGER NewTime;
    PKWAIT_BLOCK WaitBlock;
    DISPATCHER_HEADER* Object;
    PKTIMER Timer;
    NTSTATUS Status;
    ULONG Index;
    ULONG AllSignaled;

    ASSERT(WaitBlockArray != NULL);
    Thread = GetKPCR->CurrentThread;
    KiStartWait(Thread);
    WaitBlock = NULL;
    OriginalTime = Timeout;
    for (;;) {
        Thread->WaitBlockList = WaitBlockArray;
        if (Thread->KernelApcPending && Thread->WaitIrql < APC_LEVEL) {
            KiUnlockDispatcherDatabase(Thread->WaitIrql);
        } else {
            Thread->WaitStatus = STATUS_SUCCESS;
            AllSignaled = TRUE;
            for (Index = 0; Index < Count; ++Index) {
                Object = Objects[Index];
                KiAssertWaitableObject(Object);
                if (WaitType == WaitAny) {
                    if (Object->Type == MutantObject) {
                        PKMUTANT Mutant = (PKMUTANT)Object;
                        if (Object->SignalState > 0 || Thread == Mutant->OwnerThread) {
                            if (Object->SignalState != 0x80000000) {
                                KiSatisfyMutant(Mutant, Thread);
                                Status = Thread->WaitStatus | Index;
                                goto Satisfied;
                            }
                            KiUnlockDispatcherDatabase(Thread->WaitIrql);
                            RtlRaiseStatus(STATUS_MUTANT_LIMIT_EXCEEDED);
                        }
                    } else if (Object->SignalState > 0) {
                        KiSatisfyObject(Object);
                        Status = Index;
                        goto Satisfied;
                    }
                } else if (Object->Type == MutantObject) {
                    PKMUTANT Mutant = (PKMUTANT)Object;
                    if (Thread == Mutant->OwnerThread && Object->SignalState == 0x80000000) {
                        KiUnlockDispatcherDatabase(Thread->WaitIrql);
                        RtlRaiseStatus(STATUS_MUTANT_LIMIT_EXCEEDED);
                    } else if (Object->SignalState <= 0 && Thread != Mutant->OwnerThread) {
                        AllSignaled = FALSE;
                    }
                } else if (Object->SignalState <= 0) {
                    AllSignaled = FALSE;
                }
                WaitBlock = &WaitBlockArray[Index];
                WaitBlock->Object = Object;
                WaitBlock->WaitKey = (USHORT)Index;
                WaitBlock->WaitType = (USHORT)WaitType;
                WaitBlock->Thread = Thread;
                WaitBlock->NextWaitBlock = WaitBlock + 1;
            }
            if (WaitType == WaitAll && AllSignaled) {
                WaitBlock->NextWaitBlock = WaitBlockArray;
                KiWaitSatisfyAll(WaitBlock);
                Status = Thread->WaitStatus;
                goto Satisfied;
            }
            KiCheckAlert(Thread, WaitMode, Alertable, Status);
            if (Timeout != NULL) {
                if (Timeout->QuadPart == 0) {
                    Status = STATUS_TIMEOUT;
                    goto Satisfied;
                }
                Timer = &Thread->Timer;
                WaitBlock->NextWaitBlock = &Thread->TimerWaitBlock;
                WaitBlock = &Thread->TimerWaitBlock;
                InitializeListHead(&Timer->Header.WaitListHead);
                if (!KiInsertTreeTimer(Timer, Timeout->QuadPart)) {
                    Status = STATUS_TIMEOUT;
                    goto Satisfied;
                }
                DueTime.QuadPart = Timer->DueTime.QuadPart;
            }
            WaitBlock->NextWaitBlock = WaitBlockArray;
            WaitBlock = WaitBlockArray;
            do {
                Object = WaitBlock->Object;
                InsertTailList(&Object->WaitListHead, &WaitBlock->WaitListEntry);
                WaitBlock = WaitBlock->NextWaitBlock;
            } while (WaitBlock != WaitBlockArray);
            Status = KiBlockForWait(Thread, WaitMode, Alertable, WaitReason);
            if (Status != STATUS_KERNEL_APC) {
                return Status;
            }
            if (Timeout != NULL) {
                Timeout = KiComputeWaitInterval(OriginalTime, &DueTime, &NewTime);
            }
        }
        Thread->WaitIrql = KfLockDispatcherDatabase();
    }

Satisfied:
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KiAdjustQuantumThread(Thread);
    goto Complete;

Alerted:
    KiUnlockDispatcherDatabase(Thread->WaitIrql);

Complete:
    if (Status == STATUS_USER_APC) {
        KiDeliverUserApc();
    }
    return Status;
}

NTSTATUS KeWaitForSingleObject(PVOID Object, ULONG WaitReason, UCHAR WaitMode, BOOLEAN Alertable,
                               PLARGE_INTEGER Timeout) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    DISPATCHER_HEADER* Header = Object;
    PLARGE_INTEGER OriginalTime;
    LARGE_INTEGER DueTime;
    LARGE_INTEGER NewTime;
    KWAIT_BLOCK WaitBlock;
    PKWAIT_BLOCK TimerWaitBlock;
    PKTIMER Timer;
    NTSTATUS Status;

    KiStartWait(Thread);
    OriginalTime = Timeout;
    for (;;) {
        if (Thread->KernelApcPending && Thread->WaitIrql < APC_LEVEL) {
            KiUnlockDispatcherDatabase(Thread->WaitIrql);
        } else {
            Thread->WaitStatus = STATUS_SUCCESS;
            KiAssertWaitableObject(Header);
            if (Header->Type == MutantObject) {
                PKMUTANT Mutant = Object;
                if (Header->SignalState > 0 || Thread == Mutant->OwnerThread) {
                    if (Header->SignalState != 0x80000000) {
                        KiSatisfyMutant(Mutant, Thread);
                        Status = Thread->WaitStatus;
                        break;
                    }
                    KiUnlockDispatcherDatabase(Thread->WaitIrql);
                    RtlRaiseStatus(STATUS_MUTANT_LIMIT_EXCEEDED);
                }
            } else if (Header->SignalState > 0) {
                KiSatisfyObject(Header);
                Status = STATUS_SUCCESS;
                break;
            }

            Thread->WaitBlockList = &WaitBlock;
            WaitBlock.Object = Object;
            WaitBlock.WaitKey = 0;
            WaitBlock.WaitType = WaitAny;
            WaitBlock.Thread = Thread;
            KiCheckAlert(Thread, WaitMode, Alertable, Status);
            if (Timeout != NULL) {
                if (Timeout->QuadPart == 0) {
                    Status = STATUS_TIMEOUT;
                    break;
                }
                TimerWaitBlock = &Thread->TimerWaitBlock;
                Timer = &Thread->Timer;
                WaitBlock.NextWaitBlock = TimerWaitBlock;
                Timer->Header.WaitListHead.Flink = &TimerWaitBlock->WaitListEntry;
                Timer->Header.WaitListHead.Blink = &TimerWaitBlock->WaitListEntry;
                TimerWaitBlock->NextWaitBlock = &WaitBlock;
                if (!KiInsertTreeTimer(Timer, Timeout->QuadPart)) {
                    Status = STATUS_TIMEOUT;
                    break;
                }
                DueTime.QuadPart = Timer->DueTime.QuadPart;
            } else {
                WaitBlock.NextWaitBlock = &WaitBlock;
            }
            InsertTailList(&Header->WaitListHead, &WaitBlock.WaitListEntry);
            Status = KiBlockForWait(Thread, WaitMode, Alertable, WaitReason);
            if (Status != STATUS_KERNEL_APC) {
                return Status;
            }
            if (Timeout != NULL) {
                Timeout = KiComputeWaitInterval(OriginalTime, &DueTime, &NewTime);
            }
        }
        Thread->WaitIrql = KfLockDispatcherDatabase();
    }
    KiUnlockDispatcherDatabaseFromRaisedIrql();
    KiAdjustQuantumThread(Thread);
    goto Complete;

Alerted:
    KiUnlockDispatcherDatabase(Thread->WaitIrql);

Complete:
    if (Status == STATUS_USER_APC) {
        KiDeliverUserApc();
    }
    return Status;
}
