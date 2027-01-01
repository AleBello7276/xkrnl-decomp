#include "ke_d/xipi.h"

#include <ke_d/dispatcher.h>
#include <ke_d/spinlock.h>

extern ULONG KeNumberProcessors;
extern KSPIN_LOCK KiSynchronousIpiLock;

void KdPollFreezeExecution(PVOID TrapFrame);

#define YieldProcessor() __emit(0x7FFFFB78) // mr r31, r31

void KiIpiGenericCallTarget(PKPRCB Source, PVOID Routine, PVOID Context, PVOID Barrier) {
    volatile LONG* Count = Barrier;

    _InterlockedDecrement(Count);
    while (*Count) {
        KdPollFreezeExecution(NULL);
        YieldProcessor();
    }
    ((PKIPI_BROADCAST_WORKER)Routine)((ULONG_PTR)Context);
    KiIpiSignalPacketDone(Source);
}

__forceinline void KiIpiStallOnPacketTargets(void) {
    PKPRCB Prcb = &GetKPCR->Prcb;

    while (Prcb->TargetSet) {
        YieldProcessor();
    }
}

ULONG_PTR KeIpiGenericCall(PKIPI_BROADCAST_WORKER Routine, ULONG_PTR Context) {
    KIRQL OldIrql;
    volatile LONG Count;
    ULONG Targets;
    ULONG_PTR Result;

    OldIrql = GetKPCR->m_currentIrql;
    if (OldIrql < DISPATCH_LEVEL) {
        KfRaiseIrql(DISPATCH_LEVEL);
    }
    KeAcquireSpinLockAtRaisedIrql(&KiSynchronousIpiLock);
    Count = KeNumberProcessors;
    Targets = KeActiveProcessors & ~GetKPCR->Prcb.SetMember;
    if (Targets) {
        KiIpiSendPacket(Targets, KiIpiGenericCallTarget, (PVOID)Routine, (PVOID)Context, (PVOID)&Count);
    }
    // Release the other CPUs only once the initiator has reached IPI level.
    while (Count != 1) {
        YieldProcessor();
    }
    KfRaiseIrql(IPI_LEVEL);
    Count = 0;
    Result = Routine(Context);
    if (Targets) {
        KiIpiStallOnPacketTargets();
    }
    KeReleaseSpinLockFromRaisedIrql(&KiSynchronousIpiLock);
    KfLowerIrql(OldIrql);
    return Result;
}
