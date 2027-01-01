#include <ex_d/timer.h>
#include <ex_d/pool.h>
#include <init/kdataseg.h>
#include <ke_d/apcobj.h>
#include <ke_d/dpcobj.h>
#include <ke_d/miscc.h>
#include <ke_d/spinlock.h>

#pragma function(memset)

void ExpDeleteTimer(PVOID Object);

const OBJECT_TYPE ExTimerObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, ExpDeleteTimer, NULL, NULL, 'emiT'
};

void ExpTimerDpcRoutine(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PETIMER Timer = Context;
    KIRQL OldIrql = KfAcquireSpinLock(&Timer->Lock);

    if (Timer->ApcAssociated) {
        KeInsertQueueApc(&Timer->TimerApc, Argument1, Argument2, 0);
    }
    KfReleaseSpinLock(&Timer->Lock, OldIrql);
}

void ExpDeleteTimer(PVOID Object) {
    KeCancelTimer(&((PETIMER)Object)->KeTimer);
}

NTSTATUS NtCreateTimer(HANDLE* Handle, POBJECT_ATTRIBUTES Attributes, TIMER_TYPE Type) {
    NTSTATUS Status;
    PETIMER Timer;
    PVOID Object;

    if (Type != NotificationTimer && Type != SynchronizationTimer) {
        return STATUS_INVALID_PARAMETER;
    }
    Status = ObCreateObject(&ExTimerObjectType, Attributes, sizeof(ETIMER), &Object);
    if (NT_SUCCESS(Status)) {
        Timer = Object;
        memset(Timer, 0, sizeof(ETIMER));
        KeInitializeDpc(&Timer->TimerDpc, ExpTimerDpcRoutine, Timer);
        KeInitializeTimerEx(&Timer->KeTimer, Type, KeGetCurrentProcessType());
        Status = ObInsertObject(Timer, Attributes, 0, Handle);
    }
    return Status;
}

NTSTATUS NtQueryTimer(HANDLE Handle, PTIMER_BASIC_INFORMATION Information) {
    NTSTATUS Status;
    PETIMER Timer;
    LONGLONG Remaining;
    BOOLEAN State;

    Status = ObReferenceObjectByHandle(Handle, &ExTimerObjectType, (PVOID*)&Timer);
    if (NT_SUCCESS(Status)) {
        State = (BOOLEAN)Timer->KeTimer.Header.SignalState;
        Remaining = Timer->KeTimer.DueTime.QuadPart - KeTimeStampBundle.InterruptTime.QuadPart;
        ObDereferenceObject(Timer);
        Information->TimerState = State;
        Information->RemainingTime.QuadPart = Remaining;
    }
    return Status;
}

void ExpTimerApcRoutine(PKAPC Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* Context,
                        PVOID* Argument1, PVOID* Argument2) {
    PETIMER Timer = CONTAINING_RECORD(Apc, ETIMER, TimerApc);
    PKTHREAD Thread = GetKPCR->CurrentThread;
    ULONG Dereference = FALSE;
    KIRQL OldIrql;

    OldIrql = KfAcquireSpinLock(&Timer->Lock);
    KeAcquireSpinLockAtRaisedIrql(&Thread->ActiveTimerListLock);
    if (Timer->ApcAssociated && Thread == Timer->TimerApc.Thread) {
        if (!Timer->Period) {
            RemoveEntryList(&Timer->ActiveTimerListEntry);
            Timer->ApcAssociated = FALSE;
            Dereference = TRUE;
        }
    } else {
        *NormalRoutine = NULL;
    }
    KeReleaseSpinLockFromRaisedIrql(&Thread->ActiveTimerListLock);
    KfReleaseSpinLock(&Timer->Lock, OldIrql);
    if (Dereference) {
        ObDereferenceObject(Timer);
    }
}

void ExTimerRundown(void) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    KIRQL OldIrql;
    PLIST_ENTRY Entry;
    PETIMER Timer;
    ULONG Dereference;

    OldIrql = KfAcquireSpinLock(&Thread->ActiveTimerListLock);
    while ((Entry = Thread->ActiveTimerListHead.Flink) != &Thread->ActiveTimerListHead) {
        Timer = CONTAINING_RECORD(Entry, ETIMER, ActiveTimerListEntry);
        // Keep the timer alive while acquiring the two locks in timer-first order.
        ObReferenceObject(Timer);
        KfReleaseSpinLock(&Thread->ActiveTimerListLock, OldIrql);
        OldIrql = KfAcquireSpinLock(&Timer->Lock);
        KeAcquireSpinLockAtRaisedIrql(&Thread->ActiveTimerListLock);
        if (Timer->ApcAssociated && Thread == Timer->TimerApc.Thread) {
            RemoveEntryList(&Timer->ActiveTimerListEntry);
            Timer->ApcAssociated = FALSE;
            KeCancelTimer(&Timer->KeTimer);
            KeRemoveQueueDpc(&Timer->TimerDpc);
            KeRemoveQueueApc(&Timer->TimerApc);
            Dereference = TRUE;
        } else {
            Dereference = FALSE;
        }
        KeReleaseSpinLockFromRaisedIrql(&Thread->ActiveTimerListLock);
        KfReleaseSpinLock(&Timer->Lock, OldIrql);
        if (Dereference) {
            ObDereferenceObject(Timer);
        }
        ObDereferenceObject(Timer);
        OldIrql = KfAcquireSpinLock(&Thread->ActiveTimerListLock);
    }
    KfReleaseSpinLock(&Thread->ActiveTimerListLock, OldIrql);
}

// An associated APC holds an extra timer reference until the caller drops it outside the lock.
static __forceinline ULONG ExpCancelTimer(PETIMER Timer) {
    if (Timer->ApcAssociated) {
        PKTHREAD Thread = Timer->TimerApc.Thread;
        KeAcquireSpinLockAtRaisedIrql(&Thread->ActiveTimerListLock);
        RemoveEntryList(&Timer->ActiveTimerListEntry);
        Timer->ApcAssociated = FALSE;
        KeReleaseSpinLockFromRaisedIrql(&Thread->ActiveTimerListLock);
        KeCancelTimer(&Timer->KeTimer);
        KeRemoveQueueDpc(&Timer->TimerDpc);
        KeRemoveQueueApc(&Timer->TimerApc);
        return TRUE;
    }
    KeCancelTimer(&Timer->KeTimer);
    return FALSE;
}

NTSTATUS NtCancelTimer(HANDLE Handle, BOOLEAN* CurrentState) {
    NTSTATUS Status;
    PVOID Object;
    PETIMER Timer;
    KIRQL OldIrql;
    ULONG Dereference;
    BOOLEAN State;

    Status = ObReferenceObjectByHandle(Handle, &ExTimerObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        Timer = Object;
        OldIrql = KfAcquireSpinLock(&Timer->Lock);
        Dereference = ExpCancelTimer(Timer);
        KfReleaseSpinLock(&Timer->Lock, OldIrql);
        if (Dereference) {
            ObDereferenceObject(Timer);
        }
        State = (BOOLEAN)Timer->KeTimer.Header.SignalState;
        ObDereferenceObject(Timer);
        if (CurrentState) {
            *CurrentState = State;
        }
    }
    return Status;
}

NTSTATUS NtSetTimerEx(HANDLE Handle, PLARGE_INTEGER DueTime, PKNORMAL_ROUTINE ApcRoutine, UCHAR ApcMode,
                      PVOID ApcContext, BOOLEAN Resume, LONG Period, BOOLEAN* PreviousState) {
    NTSTATUS Status;
    LONGLONG Time;
    PVOID Object;
    PETIMER Timer;
    KIRQL OldIrql;
    ULONG Dereference;
    ULONG Associated;
    BOOLEAN State;

    if (Period < 0) {
        return STATUS_INVALID_PARAMETER;
    }
    Time = DueTime->QuadPart;
    Status = ObReferenceObjectByHandle(Handle, &ExTimerObjectType, &Object);
    if (NT_SUCCESS(Status) && Resume) {
        Status = STATUS_TIMER_RESUME_IGNORED;
    }
    if (NT_SUCCESS(Status)) {
        Timer = Object;
        OldIrql = KfAcquireSpinLock(&Timer->Lock);
        Dereference = ExpCancelTimer(Timer);
        State = (BOOLEAN)Timer->KeTimer.Header.SignalState;
        Timer->Period = Period;
        if (ApcRoutine) {
            PKTHREAD Thread = GetKPCR->CurrentThread;
            PLIST_ENTRY Head;
            PLIST_ENTRY Tail;

            KeInitializeApc(&Timer->TimerApc, Thread, ExpTimerApcRoutine, NULL, ApcRoutine, ApcMode, ApcContext);
            KeAcquireSpinLockAtRaisedIrql(&Thread->ActiveTimerListLock);
            Head = &Thread->ActiveTimerListHead;
            Tail = Head->Blink;
            Timer->ActiveTimerListEntry.Flink = Head;
            Timer->ActiveTimerListEntry.Blink = Tail;
            Tail->Flink = &Timer->ActiveTimerListEntry;
            Head->Blink = &Timer->ActiveTimerListEntry;
            Timer->ApcAssociated = TRUE;
            KeReleaseSpinLockFromRaisedIrql(&Thread->ActiveTimerListLock);
            KeSetTimerEx(&Timer->KeTimer, Time, Period, &Timer->TimerDpc);
            Associated = TRUE;
        } else {
            KeSetTimerEx(&Timer->KeTimer, Time, Period, NULL);
            Associated = FALSE;
        }
        KfReleaseSpinLock(&Timer->Lock, OldIrql);
        if (Dereference) {
            ObDereferenceObject(Timer);
        }
        if (!Associated) {
            ObDereferenceObject(Timer);
        }
        if (PreviousState) {
            *PreviousState = State;
        }
    }
    return Status;
}
