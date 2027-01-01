#include "ke_d/miscc.h"

#include <init/kdataseg.h>
#include <ke_d/dpcobj.h>
#include <ke_d/dpcsup.h>
#include <ke_d/eventobj.h>
#include <ke_d/wait.h>

// A caller at DISPATCH_LEVEL drains DPCs until Done is set. At lower IRQL it can wait on Event.
typedef struct _KDPC_CALL {
    PKDEFERRED_ROUTINE Routine;
    PVOID Context;
    union {
        KEVENT Event;
        volatile ULONG Done;
    };
} KDPC_CALL, *PKDPC_CALL;

extern PKSWAP_NOTIFY KiContextSwapNotification;
extern PKPAGE_RELOCATION_NOTIFY KiPageRelocationNotification;
PKPROFILER_ISR PtrProfilerISR = NULL;

void KeRetireDpcList(void);

void KeEnterCriticalRegion(void) {
    --GetKPCR->CurrentThread->KernelApcDisable;
}

void KeLeaveCriticalRegion(void) {
    PKTHREAD Thread = GetKPCR->CurrentThread;

    ASSERT(Thread->KernelApcDisable != 0);
    if (++Thread->KernelApcDisable == 0) {
        __sync();
        if (Thread->ApcListHead[0].Flink != &Thread->ApcListHead[0]) {
            Thread->KernelApcPending = TRUE;
            KiRequestSoftwareInterrupt(APC_LEVEL);
        }
    }
}

ULONGLONG KeQueryInterruptTime(void) {
    return KeTimeStampBundle.InterruptTime.QuadPart;
}

void KeQuerySystemTime(PLARGE_INTEGER Time) {
    Time->QuadPart = KeTimeStampBundle.SystemTime.QuadPart;
}

void KiWaitableDpcShim(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PKDPC_CALL Call = Context;

    Call->Routine(Dpc, Call->Context, Argument1, Argument2);
    KeSetEvent(&Call->Event, 1, FALSE);
}

void KiBlockableDpcShim(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PKDPC_CALL Call = Context;

    Call->Routine(Dpc, Call->Context, Argument1, Argument2);
    __sync();
    Call->Done = TRUE;
}

void KeCallAndBlockOnDpcRoutine(PKDEFERRED_ROUTINE Routine, PVOID Context, ULONG Number,
                                PVOID Argument1, PVOID Argument2) {
    KDPC Dpc;
    KDPC_CALL Call;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    Call.Routine = Routine;
    Call.Context = Context;
    Call.Done = FALSE;
    __sync();
    KeInitializeDpc(&Dpc, KiBlockableDpcShim, &Call);
    Dpc.Number = (UCHAR)(Number + 1);
    KeInsertQueueDpc(&Dpc, Argument1, Argument2);
    while (!Call.Done) {
        KeRetireDpcList();
    }
}

int32_t KeGetCurrentProcessType(void) {
    int32_t Type;

    if (!GetKPCR->Prcb.DpcRoutineActive) {
        return GetKPCR->CurrentThread->ProcessType;
    }
    Type = GetKPCR->DpcProcessType;
    if (!Type) {
        KeBugCheckEx(0xF3, (ULONG_PTR)GetKPCR->CurrentDpcRoutine, 0, 0, 0);
    }
    return Type;
}

void KeSetCurrentProcessType(UCHAR Type) {
    if (GetKPCR->Prcb.DpcRoutineActive) {
        GetKPCR->DpcProcessType = Type;
    }
}

void KeSetProfilerISR(PKPROFILER_ISR Isr) {
    PtrProfilerISR = Isr;
}

void KiHandleProfilerInterrupt(PVOID Context, PVOID Registers, ULONG Argument) {
    if (PtrProfilerISR) {
        PtrProfilerISR(Context, Registers, Argument);
    }
}

void KeSetPageRelocationCallback(PKPAGE_RELOCATION_NOTIFY Callback) {
    KiPageRelocationNotification = Callback;
}

PKSWAP_NOTIFY KeRegisterSwapNotification(PKSWAP_NOTIFY Callback) {
    PKSWAP_NOTIFY Previous = KiContextSwapNotification;
    KiContextSwapNotification = Callback;
    return Previous;
}

static __forceinline void KiAppendTimer(PLIST_ENTRY Head, PKTIMER Timer) {
    PLIST_ENTRY Tail = Head->Blink;
    Timer->TimerListEntry.Flink = Head;
    Timer->TimerListEntry.Blink = Tail;
    Tail->Flink = &Timer->TimerListEntry;
    Head->Blink = &Timer->TimerListEntry;
}

void KiSetSystemTime(PKDPC Dpc, PVOID Context, PVOID NewTime, PVOID OldTime) {
    LONGLONG Time = ((PLARGE_INTEGER)NewTime)->QuadPart;
    LONGLONG Delta;
    LIST_ENTRY Absolute;
    LIST_ENTRY Expired;
    ULONG Index;
    PLIST_ENTRY Head;
    PLIST_ENTRY Entry;
    PKTIMER Timer;

    KiLockDispatcherDatabaseAtRaisedIrql();
    KfRaiseIrql(IRQL_HIGH_LEVEL);
    Delta = Time - KeTimeStampBundle.SystemTime.QuadPart;
    ((PLARGE_INTEGER)OldTime)->QuadPart = KeTimeStampBundle.SystemTime.QuadPart;
    KeTimeStampBundle.SystemTime.QuadPart = Time;
    KfLowerIrql(DISPATCH_LEVEL);

    // Relative timers keep their interrupt-time deadlines when the system clock changes.
    InitializeListHead(&Absolute);
    for (Index = 0; Index < TIMER_TABLE_SIZE; Index++) {
        Head = &KiTimerTableListHead[Index];
        Entry = Head->Flink;
        while (Entry != Head) {
            Timer = CONTAINING_RECORD(Entry, KTIMER, TimerListEntry);
            Entry = Entry->Flink;
            if (Timer->Header.Absolute) {
                RemoveEntryList(&Timer->TimerListEntry);
                KiAppendTimer(&Absolute, Timer);
            }
        }
    }

    InitializeListHead(&Expired);
    while (Absolute.Flink != &Absolute) {
        Timer = CONTAINING_RECORD(Absolute.Flink, KTIMER, TimerListEntry);
        Timer->Header.Inserted = FALSE;
        RemoveEntryList(&Timer->TimerListEntry);
        Timer->TimerListEntry.Flink = NULL;
        Timer->TimerListEntry.Blink = NULL;
        Timer->DueTime.QuadPart -= Delta;
        if (!KiReinsertTreeTimer(Timer, Timer->DueTime)) {
            Timer->Header.Inserted = TRUE;
            KiAppendTimer(&Expired, Timer);
        }
    }
    KiTimerListExpire(&Expired, DISPATCH_LEVEL);
}

NTSTATUS KeCallAndWaitForDpcRoutine(PKDEFERRED_ROUTINE Routine, PVOID Context, ULONG Number,
                                    PVOID Argument1, PVOID Argument2) {
    KDPC Dpc;
    KDPC_CALL Call;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Call.Routine = Routine;
    Call.Context = Context;
    Call.Event.Header.Type = NotificationEvent;
    Call.Event.Header.SignalState = 0;
    InitializeListHead(&Call.Event.Header.WaitListHead);
    KeInitializeDpc(&Dpc, KiWaitableDpcShim, &Call);
    Dpc.Number = (UCHAR)(Number + 1);
    KeEnterCriticalRegion();
    KeInsertQueueDpc(&Dpc, Argument1, Argument2);
    Status = KeWaitForSingleObject(&Call.Event, 0, 0, FALSE, NULL);
    KeLeaveCriticalRegion();
    return Status;
}

NTSTATUS KeSetSystemTime(PLARGE_INTEGER NewTime, PLARGE_INTEGER OldTime) {
    return KeCallAndWaitForDpcRoutine(KiSetSystemTime, NULL, 0, NewTime, OldTime);
}
