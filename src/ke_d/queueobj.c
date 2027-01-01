#include "ke_d/queueobj.h"

#include <intrinsics.h>
#include <ke_d/thredsup.h>
#include <ke_d/wait.h>

enum { QueueObject = 4, WrQueue = 4, Waiting = 5, WaitAny = 1 };

PLIST_ENTRY KeRundownQueue(PKQUEUE Queue) {
    KIRQL OldIrql;
    PLIST_ENTRY Entry;
    PLIST_ENTRY Link;

    ASSERT(Queue->Header.Type == QueueObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    Entry = Queue->EntryListHead.Flink;
    if (Entry == &Queue->EntryListHead) {
        Entry = NULL;
    } else {
        RemoveEntryList(&Queue->EntryListHead);
    }
    while ((Link = Queue->ThreadListHead.Flink) != &Queue->ThreadListHead) {
        PKTHREAD Thread = CONTAINING_RECORD(Link, KTHREAD, QueueListEntry);
        Thread->Queue = NULL;
        RemoveEntryList(Link);
    }
    KiUnlockDispatcherDatabase(OldIrql);
    return Entry;
}

void KiActivateWaiterQueue(PKQUEUE Queue) {
    PLIST_ENTRY Entry;
    PLIST_ENTRY Waiter;

    if (--Queue->CurrentCount < Queue->MaximumCount) {
        Entry = Queue->EntryListHead.Flink;
        Waiter = Queue->Header.WaitListHead.Blink;
        if (Entry != &Queue->EntryListHead && Waiter != &Queue->Header.WaitListHead) {
            RemoveEntryList(Entry);
            Entry->Flink = NULL;
            --Queue->Header.SignalState;
            KiUnwaitThread(CONTAINING_RECORD(Waiter, KWAIT_BLOCK, WaitListEntry)->Thread, (NTSTATUS)Entry, 0);
        }
    }
}

LONG KiInsertQueue(PKQUEUE Queue, PLIST_ENTRY Entry, ULONG Head) {
    LONG State;
    PKTHREAD Thread;
    PLIST_ENTRY Waiter;

    ASSERT(Queue->Header.Type == QueueObject);
    Waiter = Queue->Header.WaitListHead.Blink;
    Thread = GetKPCR->CurrentThread;
    State = Queue->Header.SignalState;
    if (Waiter != &Queue->Header.WaitListHead && Queue->CurrentCount < Queue->MaximumCount &&
        (Thread->Queue != Queue || Thread->WaitReason != WrQueue)) {
        PKTIMER Timer;

        RemoveEntryList(Waiter);
        Thread = CONTAINING_RECORD(Waiter, KWAIT_BLOCK, WaitListEntry)->Thread;
        Thread->WaitStatus = (NTSTATUS)Entry;
        ++Queue->CurrentCount;
        Thread->WaitReason = 0;
        Timer = &Thread->Timer;
        if (Timer->Header.Inserted) {
            Timer->Header.Inserted = FALSE;
            RemoveEntryList(&Timer->TimerListEntry);
            Timer->TimerListEntry.Flink = NULL;
            Timer->TimerListEntry.Blink = NULL;
        }
        KiReadyThread(Thread);
    } else {
        Queue->Header.SignalState = State + 1;
        if (Head) {
            InsertHeadList(&Queue->EntryListHead, Entry);
        } else {
            InsertTailList(&Queue->EntryListHead, Entry);
        }
    }
    return State;
}

void KeInitializeQueue(PKQUEUE Queue, ULONG Count) {
    Queue->Header.Type = QueueObject;
    Queue->Header.SignalState = 0;
    InitializeListHead(&Queue->Header.WaitListHead);
    InitializeListHead(&Queue->EntryListHead);
    InitializeListHead(&Queue->ThreadListHead);
    Queue->CurrentCount = 0;
    if (Count != 0) {
        Queue->MaximumCount = Count;
    } else {
        Queue->MaximumCount = 1;
    }
}

LONG KeInsertQueue(PKQUEUE Queue, PLIST_ENTRY Entry) {
    KIRQL OldIrql;
    LONG State;

    ASSERT(Queue->Header.Type == QueueObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = KiInsertQueue(Queue, Entry, FALSE);
    KiUnlockDispatcherDatabase(OldIrql);
    return State;
}

LONG KeInsertHeadQueue(PKQUEUE Queue, PLIST_ENTRY Entry) {
    KIRQL OldIrql;
    LONG State;

    ASSERT(Queue->Header.Type == QueueObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfLockDispatcherDatabase();
    State = KiInsertQueue(Queue, Entry, TRUE);
    KiUnlockDispatcherDatabase(OldIrql);
    return State;
}

PLIST_ENTRY KeRemoveQueue(PKQUEUE Queue, UCHAR WaitMode, PLARGE_INTEGER Timeout) {
    PKTHREAD Thread;
    PKQUEUE OldQueue;
    PLIST_ENTRY Entry;
    PLARGE_INTEGER OriginalTime;
    LARGE_INTEGER DueTime;
    LARGE_INTEGER NewTime;
    KWAIT_BLOCK WaitBlock;
    NTSTATUS WaitStatus;

    ASSERT(Queue->Header.Type == QueueObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    Thread = GetKPCR->CurrentThread;
    if (Thread->WaitNext) {
        Thread->WaitNext = FALSE;
    } else {
        Thread->WaitIrql = KfLockDispatcherDatabase();
    }

    OldQueue = Thread->Queue;
    Thread->Queue = Queue;
    if (Queue != OldQueue) {
        PLIST_ENTRY Link = &Thread->QueueListEntry;

        if (OldQueue != NULL) {
            RemoveEntryList(Link);
            KiActivateWaiterQueue(OldQueue);
        }
        InsertTailList(&Queue->ThreadListHead, Link);
    } else {
        --Queue->CurrentCount;
    }

    OriginalTime = Timeout;
    for (;;) {
        Entry = Queue->EntryListHead.Flink;
        if (Entry != &Queue->EntryListHead && Queue->CurrentCount < Queue->MaximumCount) {
            --Queue->Header.SignalState;
            ++Queue->CurrentCount;
            RemoveEntryList(Entry);
            Entry->Flink = NULL;
            break;
        }

        if (Thread->KernelApcPending && Thread->WaitIrql < APC_LEVEL) {
            ++Queue->CurrentCount;
            KiUnlockDispatcherDatabase(Thread->WaitIrql);
        } else {
            if (WaitMode && Thread->UserApcPending) {
                Entry = (PLIST_ENTRY)STATUS_USER_APC;
                ++Queue->CurrentCount;
                break;
            }

            Thread->WaitStatus = STATUS_SUCCESS;
            Thread->WaitBlockList = &WaitBlock;
            WaitBlock.Object = Queue;
            WaitBlock.WaitKey = 0;
            WaitBlock.Thread = Thread;
            WaitBlock.WaitType = WaitAny;
            if (Timeout != NULL) {
                PKTIMER Timer;
                PKWAIT_BLOCK TimerWaitBlock;

                if (Timeout->QuadPart == 0) {
                    Entry = (PLIST_ENTRY)STATUS_TIMEOUT;
                    ++Queue->CurrentCount;
                    break;
                }
                // Link the timer and queue wait blocks into one circular list.
                TimerWaitBlock = &Thread->TimerWaitBlock;
                Timer = &Thread->Timer;
                WaitBlock.NextWaitBlock = TimerWaitBlock;
                Timer->Header.WaitListHead.Flink = &TimerWaitBlock->WaitListEntry;
                Timer->Header.WaitListHead.Blink = &TimerWaitBlock->WaitListEntry;
                TimerWaitBlock->NextWaitBlock = &WaitBlock;
                if (!KiInsertTreeTimer(Timer, Timeout->QuadPart)) {
                    Entry = (PLIST_ENTRY)STATUS_TIMEOUT;
                    ++Queue->CurrentCount;
                    break;
                }
                DueTime.QuadPart = Timer->DueTime.QuadPart;
            } else {
                WaitBlock.NextWaitBlock = &WaitBlock;
            }

            InsertTailList(&Queue->Header.WaitListHead, &WaitBlock.WaitListEntry);
            Thread->Alertable = FALSE;
            Thread->WaitMode = WaitMode;
            Thread->WaitReason = WrQueue;
            Thread->State = Waiting;
            ASSERT(Thread->WaitIrql <= DISPATCH_LEVEL);
            WaitStatus = KiSwapWaitingThread();
            Thread->WaitReason = 0;
            if (WaitStatus != STATUS_KERNEL_APC) {
                return (PLIST_ENTRY)WaitStatus;
            }
            if (Timeout != NULL) {
                Timeout = KiComputeWaitInterval(OriginalTime, &DueTime, &NewTime);
            }
        }

        // A kernel APC interrupted the wait. Release this thread's slot before retrying.
        Thread->WaitIrql = KfLockDispatcherDatabase();
        --Queue->CurrentCount;
    }
    KiUnlockDispatcherDatabase(Thread->WaitIrql);
    return Entry;
}
