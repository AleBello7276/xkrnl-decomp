#include "ke_d/waitsup.h"

#include <ke_d/queueobj.h>
#include <ke_d/spinlock.h>

enum { WaitAny = 1, Waiting = 5, DeferredReady = 6 };
enum { MutantObject = 2, SemaphoreObject = 5 };
enum { LOW_REALTIME_PRIORITY = 18, WAIT_QUANTUM_DECREMENT = 10 };

static __forceinline void KiSatisfyWait(DISPATCHER_HEADER* Header, PKTHREAD Thread) {
    if ((Header->Type & 7) == 1) {
        Header->SignalState = 0;
    } else if (Header->Type == SemaphoreObject) {
        --Header->SignalState;
    } else if (Header->Type == MutantObject) {
        KiSatisfyMutant((PKMUTANT)Header, Thread);
    }
}

void KiWaitSatisfyAll(PKWAIT_BLOCK WaitBlock) {
    PKTHREAD Thread = WaitBlock->Thread;
    PKWAIT_BLOCK Block = WaitBlock;

    // The timer block is part of the ring but is not one of the requested objects.
    do {
        if (Block->WaitKey != STATUS_TIMEOUT) {
            KiSatisfyWait(Block->Object, Thread);
        }
        Block = Block->NextWaitBlock;
    } while (Block != WaitBlock);
}

void KiUnwaitThread(PKTHREAD Thread, NTSTATUS WaitStatus, LONG Increment) {
    PKWAIT_BLOCK WaitBlock;
    PKTIMER Timer;
    PKPRCB Prcb;
    PKPROCESS Process;
    LONG Priority;

    ASSERT(Thread->State == Waiting);
    Thread->WaitStatus |= WaitStatus;
    WaitBlock = Thread->WaitBlockList;
    do {
        RemoveEntryList(&WaitBlock->WaitListEntry);
        WaitBlock = WaitBlock->NextWaitBlock;
    } while (WaitBlock != Thread->WaitBlockList);
    Timer = &Thread->Timer;
    if (Timer->Header.Inserted) {
        Timer->Header.Inserted = FALSE;
        RemoveEntryList(&Timer->TimerListEntry);
        Timer->TimerListEntry.Flink = NULL;
        Timer->TimerListEntry.Blink = NULL;
    }
    if (Thread->Queue) {
        Thread->Queue->CurrentCount++;
    }

    Prcb = Thread->CurrentPrcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
    Process = Thread->Process;
    if (Thread->Priority < LOW_REALTIME_PRIORITY) {
        if (!Thread->PriorityDecrement && !Thread->DisableBoost) {
            Priority = Thread->BasePriority + Increment;
            if (Priority > Thread->Priority) {
                if (Priority >= Thread->MaximumPriority) {
                    Thread->Priority = Thread->MaximumPriority;
                } else {
                    Thread->Priority = (UCHAR)Priority;
                }
            }
        }
        if (Thread->BasePriority < Thread->MaximumPriority) {
            Thread->Quantum -= WAIT_QUANTUM_DECREMENT;
            if (Thread->Quantum <= 0) {
                Thread->Quantum = Process->ThreadQuantum;
                Thread->Priority -= Thread->PriorityDecrement + 1;
                if (Thread->Priority < Thread->BasePriority) {
                    Thread->Priority = Thread->BasePriority;
                }
                Thread->PriorityDecrement = 0;
            }
        } else {
            Thread->Quantum = Process->ThreadQuantum;
        }
    } else {
        Thread->Quantum = Process->ThreadQuantum;
    }
    // The dispatcher drains this list after releasing the wait locks.
    Thread->State = DeferredReady;
    Thread->WaitListEntry.Flink = GetKPCR->Prcb.DeferredReadyListHead;
    GetKPCR->Prcb.DeferredReadyListHead = &Thread->WaitListEntry;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
}

void KiWaitTest(PVOID Object, LONG Increment) {
    DISPATCHER_HEADER* Header = Object;
    PLIST_ENTRY Head = &Header->WaitListHead;
    PLIST_ENTRY Entry = Head->Flink;
    PKWAIT_BLOCK WaitBlock;
    PKWAIT_BLOCK Block;
    PKTHREAD Thread;

    while (Header->SignalState > 0 && Entry != Head) {
        WaitBlock = CONTAINING_RECORD(Entry, KWAIT_BLOCK, WaitListEntry);
        Thread = WaitBlock->Thread;
        // A successful wait unlinks its own entry. Save the predecessor before waking it.
        if (WaitBlock->WaitType != WaitAny) {
            for (Block = WaitBlock->NextWaitBlock; Block != WaitBlock; Block = Block->NextWaitBlock) {
                DISPATCHER_HEADER* Other;

                if (Block->WaitKey == STATUS_TIMEOUT) {
                    continue;
                }
                Other = Block->Object;
                if (Other->Type == MutantObject && Other->SignalState <= 0 &&
                    Thread == ((PKMUTANT)Other)->OwnerThread) {
                    continue;
                }
                if (Other->SignalState <= 0) {
                    goto NextEntry;
                }
            }
            Entry = Entry->Blink;
            KiWaitSatisfyAll(WaitBlock);
        } else {
            Entry = Entry->Blink;
            KiSatisfyWait(Header, Thread);
        }
        KiUnwaitThread(Thread, WaitBlock->WaitKey, Increment);
    NextEntry:
        Entry = Entry->Flink;
    }
}
