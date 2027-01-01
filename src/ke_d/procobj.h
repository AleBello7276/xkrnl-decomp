#pragma once

#include <krnl.h>

// KeSystemProcess, KeTitleProcess and KeIdleProcess are 0x60 bytes apart.
typedef struct _KPROCESS {
    KSPIN_LOCK ThreadListLock;
    LIST_ENTRY ThreadListHead;
    LONG ThreadQuantum;
    ULONG DirectoryTableBase;
    ULONG ThreadCount;
    UCHAR MinimumPriority;
    UCHAR BasePriority;
    UCHAR MaximumPriority;
    BOOLEAN DisableQuantum;
    ULONG DefaultKernelStackSize;
    PVOID TlsRawData;
    ULONG TlsDataSize;
    ULONG TlsRawDataSize;
    USHORT TlsSlotBytes;
    BOOLEAN Terminating;
    UCHAR ProcessType;
    ULONG TlsSlotBitmap[8];  // +0x30, most significant bit first
    ULONG Reserved50;
    LIST_ENTRY ListHead54;
    ULONG Reserved5C;
} KPROCESS, *PKPROCESS;

void KeSetTlsConfigurationProcess(PKPROCESS Process, ULONG Slots, ULONG RawDataSize, ULONG DataSize,
                                  PVOID RawData);
void KeSetDefaultKernelStackSizeProcess(PKPROCESS Process, ULONG Size);
void KeStartBackgroundScheduling(void);
void KeSetBackgroundScheduleQuanta(ULONG Ticks);
ULONG KeQueryBackgroundProcessors(void);
void KeSetBackgroundProcessors(ULONG Processors);
void KeResetTitleProcess(void);
void KiInitializeProcess(PKPROCESS Process, UCHAR MinimumPriority, UCHAR BasePriority,
                         UCHAR MaximumPriority, UCHAR ProcessType);
