#pragma once

#include <krnl.h>

struct _KINTERRUPT;
typedef BOOLEAN (*PKSERVICE_ROUTINE)(struct _KINTERRUPT* Interrupt, PVOID ServiceContext);

typedef struct _KINTERRUPT {
    PKSERVICE_ROUTINE ServiceRoutine;
    PVOID ServiceContext;
    ULONG Reserved08;
    ULONG Reserved0C;
    KIRQL Irql;
    KIRQL SynchronizeIrql;
    UCHAR Mode;
    UCHAR Number;
} KINTERRUPT, *PKINTERRUPT;

void KeInitializeInterrupt(PKINTERRUPT Interrupt, PKSERVICE_ROUTINE ServiceRoutine, PVOID ServiceContext,
                           KIRQL Irql, ULONG Mode, ULONG ProcessorMask);
BOOL KeConnectInterrupt(PKINTERRUPT Interrupt);
BOOL KeDisconnectInterrupt(PKINTERRUPT Interrupt);
