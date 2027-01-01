#include "ke_d/yield.h"

#include <ke_d/dispatcher.h>
#include <ke_d/spinlock.h>
#include <ke_d/thredsup.h>

enum { LOW_REALTIME_PRIORITY = 18 };

NTSTATUS KiSwapThread(void);

NTSTATUS NtYieldExecution(void) {
    PKTHREAD Thread = GetKPCR->CurrentThread;
    PKPRCB Prcb;
    LONG Priority;

    Thread->WaitIrql = KeRaiseIrqlToDpcLevel();
    Prcb = &GetKPCR->Prcb;
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&Prcb->PrcbLock);
    if (Prcb->NextThread == NULL) {
        Prcb->NextThread = KiFindReadyThread(Prcb, 1);
    }
    if (Prcb->NextThread != NULL) {
        Thread->Quantum = Thread->Process->ThreadQuantum;
        Priority = Thread->Priority;
        if (Priority < LOW_REALTIME_PRIORITY) {
            Priority -= Thread->PriorityDecrement + 1;
            if (Priority < Thread->BasePriority) {
                Priority = Thread->BasePriority;
            }
            Thread->PriorityDecrement = 0;
        }
        Thread->Priority = (UCHAR)Priority;
        KiQueueReadyThread(Thread);
        KiSwapThread();
        return STATUS_SUCCESS;
    }
    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    KeReleaseSpinLockFromRaisedIrql(&Prcb->PrcbLock);
    KfLowerIrql(Thread->WaitIrql);
    return STATUS_NO_YIELD_PERFORMED;
}
