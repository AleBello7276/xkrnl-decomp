#pragma once

#include <krnl.h>

#define IPI_LEVEL 0x78

typedef void (*PKIPI_WORKER)(PKPRCB Source, PVOID Argument1, PVOID Argument2, PVOID Argument3);

void KiIpiSend(ULONG TargetSet, ULONG Request);
void KiIpiSendPacket(ULONG TargetSet, PKIPI_WORKER Worker, PVOID Argument1, PVOID Argument2, PVOID Argument3);
void KiIpiSignalPacketDone(PKPRCB Source);
PVOID KiIpiInterrupt(PVOID TrapFrame, KIRQL OldIrql, volatile ULONGLONG* Controller);
void KiIpiProcessPacket(void);
