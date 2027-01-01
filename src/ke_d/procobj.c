#include "ke_d/procobj.h"

#include <ke_d/dispatcher.h>
#include <mmx_d/mmsup.h>

extern KPROCESS KeTitleProcess;
extern ULONG KiBackgroundProcessors;
extern ULONG KiDecrementerTicks;

void KeSetTlsConfigurationProcess(PKPROCESS Process, ULONG Slots, ULONG RawDataSize, ULONG DataSize,
                                  PVOID RawData) {
    ULONG Index;
    ULONG Remaining;

    ASSERT(Process->TlsSlotBytes == 0);
    ASSERT(Process->TlsDataSize == 0);
    ASSERT(Process->TlsRawDataSize == 0);
    ASSERT(Process->TlsRawData == NULL);
    Slots = ALIGN_UP(Slots, 4);
    ASSERT(Slots <= 256);

    // This build stores DataSize in both fields and ignores RawDataSize.
    Process->TlsDataSize = DataSize;
    Process->TlsRawDataSize = DataSize;
    Process->TlsRawData = RawData;
    Process->TlsSlotBytes = (USHORT)(Slots * sizeof(PVOID));
    for (Index = 0; Index < Slots / 32; Index++) {
        Process->TlsSlotBitmap[Index] = ~0UL;
    }
    Remaining = Slots % 32;
    if (Remaining) {
        Process->TlsSlotBitmap[Index] = ~0UL << (32 - Remaining);
    }
}

void KeSetDefaultKernelStackSizeProcess(PKPROCESS Process, ULONG Size) {
    Size = ALIGN_UP(Size, 0x1000);
    if (Size < 0x4000) {
        Size = 0x4000;
    }
    Process->DefaultKernelStackSize = Size;
}

void KeStartBackgroundScheduling(void) {
    ULONG Processors;
    ULONG Current;

    ASSERT(GetKPCR->m_currentIrql >= DISPATCH_LEVEL);
    Current = GetKPCR->Prcb.SetMember;
    Processors = KiBackgroundProcessors & KeActiveProcessors;
    if (Current & Processors) {
        Processors &= ~Current;
        GetKPCR->StartBackgroundScheduling = TRUE;
        GetKPCR->QuantumEnd = TRUE;
        GetKPCR->DispatchInterruptPending = DISPATCH_LEVEL;
    }
    if (Processors) {
        KiIpiSend(Processors, 0x22);
    }
}

void KeSetBackgroundScheduleQuanta(ULONG Ticks) {
    KiDecrementerTicks = Ticks;
}

ULONG KeQueryBackgroundProcessors(void) {
    return KiBackgroundProcessors;
}

void KeSetBackgroundProcessors(ULONG Processors) {
    KiBackgroundProcessors = Processors;
}

void KeResetTitleProcess(void) {
    ASSERT(KeTitleProcess.ThreadListHead.Flink == &KeTitleProcess.ThreadListHead);
    ASSERT(KeTitleProcess.ThreadCount == 0);
    KeTitleProcess.ThreadQuantum = 60;
    KeTitleProcess.DisableQuantum = FALSE;
    KeTitleProcess.DefaultKernelStackSize = 0x4000;
    KeTitleProcess.TlsRawData = NULL;
    KeTitleProcess.TlsDataSize = 0;
    KeTitleProcess.TlsRawDataSize = 0;
    KeTitleProcess.TlsSlotBytes = 0;
    KeTitleProcess.Terminating = FALSE;
}

void KiInitializeProcess(PKPROCESS Process, UCHAR MinimumPriority, UCHAR BasePriority,
                         UCHAR MaximumPriority, UCHAR ProcessType) {
    Process->MinimumPriority = MinimumPriority;
    Process->BasePriority = BasePriority;
    Process->MaximumPriority = MaximumPriority;
    Process->ProcessType = ProcessType;
    Process->DirectoryTableBase = (ULONG_PTR)MmPdeDatabase & 0x7FFFFFFF;
    InitializeListHead(&Process->ThreadListHead);
    Process->ThreadQuantum = 60;
    Process->DefaultKernelStackSize = 0x4000;
    InitializeListHead(&Process->ListHead54);
}
