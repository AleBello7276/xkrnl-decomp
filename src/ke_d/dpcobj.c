#include "ke_d/dpcobj.h"

#include "intrinsics.h"
#include "ke_d/dispatcher.h"
#include "ke_d/spinlock.h"

enum { DpcObject = 0x13 };

extern PKPRCB KiProcessorBlock[];

#define KeGetCurrentPrcb() (&GetKPCR->Prcb)

void KeInitializeDpc(PKDPC Dpc, PKDEFERRED_ROUTINE DeferredRoutine, PVOID DeferredContext) {
    Dpc->Type = DpcObject;
    Dpc->Inserted = 0;
    Dpc->Number = 0;
    Dpc->DeferredRoutine = DeferredRoutine;
    Dpc->DeferredContext = DeferredContext;
}

BOOL KeInsertQueueDpc(PKDPC Dpc, PVOID SystemArgument1, PVOID SystemArgument2) {
    KIRQL OldIrql;
    PKPRCB Prcb;
    ULONG Number;
    ULONG Inserted;
    ULONG RequestInterrupt;

    ASSERT(Dpc->Type == DpcObject);
    OldIrql = KfRaiseIrql(IRQL_HIGH_LEVEL);
    Number = Dpc->Number;
    if (Number) {
        ASSERT((1UL << (Number - 1)) & KeActiveProcessors);
        Prcb = KiProcessorBlock[Number - 1];
    } else {
        Prcb = KeGetCurrentPrcb();
        Number = GetKPCR->Prcb.Number + 1;
    }
    KeAcquireSpinLockAtRaisedIrql(&Prcb->DpcLock);
    Inserted = Dpc->Inserted;
    RequestInterrupt = FALSE;
    if (!Inserted) {
        PLIST_ENTRY Head = &Prcb->DpcListHead;
        PLIST_ENTRY Tail;
        PKPRCB CurrentPrcb = KeGetCurrentPrcb();

        Dpc->Inserted = (UCHAR)Number;
        Dpc->SystemArgument1 = SystemArgument1;
        Dpc->SystemArgument2 = SystemArgument2;
        Tail = Head->Blink;
        Dpc->DpcListEntry.Flink = Head;
        Dpc->DpcListEntry.Blink = Tail;
        Tail->Flink = &Dpc->DpcListEntry;
        Head->Blink = &Dpc->DpcListEntry;

        if (Prcb != CurrentPrcb) {
            __sync();
        }
        if (!Prcb->DpcRoutineActive && !Prcb->DpcInterruptRequested) {
            RequestInterrupt = TRUE;
            Prcb->DpcInterruptRequested = TRUE;
        }
    }
    KeReleaseSpinLockFromRaisedIrql(&Prcb->DpcLock);
    if (RequestInterrupt) {
        if (Prcb == KeGetCurrentPrcb()) {
            GetKPCR->DispatchInterruptPending = DISPATCH_LEVEL;
        } else {
            KiIpiSend(1UL << (Number - 1), DISPATCH_LEVEL);
        }
    }
    KfLowerIrql(OldIrql);
    return Inserted == 0;
}

BOOL KeRemoveQueueDpc(PKDPC Dpc) {
    KIRQL OldIrql;
    ULONG Inserted;
    PKPRCB Prcb;

    ASSERT(Dpc->Type == DpcObject);
    OldIrql = KfRaiseIrql(IRQL_HIGH_LEVEL);
    Inserted = Dpc->Inserted;
    if (Inserted) {
        Prcb = KiProcessorBlock[Inserted - 1];
        KeAcquireSpinLockAtRaisedIrql(&Prcb->DpcLock);
        if (Dpc->Inserted) {
            RemoveEntryList(&Dpc->DpcListEntry);
            Dpc->Inserted = 0;
        }
        KeReleaseSpinLockFromRaisedIrql(&Prcb->DpcLock);
    }
    KfLowerIrql(OldIrql);
    return Inserted != 0;
}
