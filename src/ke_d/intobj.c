#include "ke_d/intobj.h"

#include <ke_d/eventobj.h>
#include <ke_d/miscc.h>
#include <ke_d/wait.h>

enum { INTERRUPT_CONNECTED = 0x80, INTERRUPT_MODE_MASK = 0x7F };

void KiUnexpectedExternalInterrupt(void);
void HalEnableBusIrql(KIRQL Irql, ULONG Mode, UCHAR Number);
void HalDisableBusIrql(KIRQL Irql, UCHAR Number);

KEVENT KiConnectInterruptLock = {
    {SynchronizationEvent, 0, {0}, FALSE, 1,
     {&KiConnectInterruptLock.Header.WaitListHead, &KiConnectInterruptLock.Header.WaitListHead}}
};

void KeInitializeInterrupt(PKINTERRUPT Interrupt, PKSERVICE_ROUTINE ServiceRoutine, PVOID ServiceContext,
                           KIRQL Irql, ULONG Mode, ULONG ProcessorMask) {
    ULONG Number;

    ASSERT(((ULONG_PTR)Interrupt & 3) == 0);
    ASSERT((Irql & 3) == 0);
    ASSERT(Irql <= IRQL_HIGH_LEVEL);
    ASSERT(ProcessorMask != 0);
    ASSERT((KeActiveProcessors & ProcessorMask) == ProcessorMask);
    Number = ProcessorMask ? 31 - _CountLeadingZeros(ProcessorMask) : 0;
    Interrupt->ServiceRoutine = ServiceRoutine;
    Interrupt->ServiceContext = ServiceContext;
    Interrupt->Reserved08 = 0;
    Interrupt->Reserved0C = 0;
    Interrupt->Irql = Irql;
    Interrupt->SynchronizeIrql = Irql;
    Interrupt->Number = (UCHAR)Number;
    Interrupt->Mode = (UCHAR)(Mode & INTERRUPT_MODE_MASK);
}

// The low bit distinguishes a KINTERRUPT pointer from a direct handler address.
void KiConnectInterruptDpc(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PKINTERRUPT Interrupt = Context;
    ULONG Index;

    ASSERT(!(Interrupt->Mode & INTERRUPT_CONNECTED));
    Index = Interrupt->Irql >> 2;
    if (GetKPCR->InterruptRoutine[Index] == (ULONG_PTR)KiUnexpectedExternalInterrupt) {
        GetKPCR->InterruptRoutine[Index] = (ULONG_PTR)Interrupt | 1;
        Interrupt->Mode |= INTERRUPT_CONNECTED;
        *(ULONG*)Argument1 = TRUE;
    }
}

BOOL KeConnectInterrupt(PKINTERRUPT Interrupt) {
    ULONG Connected;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    KeWaitForSingleObject(&KiConnectInterruptLock, 0, 0, FALSE, NULL);
    Connected = FALSE;
    if (!(Interrupt->Mode & INTERRUPT_CONNECTED)) {
        KeCallAndWaitForDpcRoutine(KiConnectInterruptDpc, Interrupt, Interrupt->Number, &Connected, NULL);
        if (Connected) {
            HalEnableBusIrql(Interrupt->Irql, Interrupt->Mode & INTERRUPT_MODE_MASK, Interrupt->Number);
        }
    }
    KeSetEvent(&KiConnectInterruptLock, 1, FALSE);
    return Connected;
}

void KiDisconnectInterruptDpc(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2) {
    PKINTERRUPT Interrupt = Context;
    ULONG Index = Interrupt->Irql >> 2;

    if (GetKPCR->InterruptRoutine[Index] == ((ULONG_PTR)Interrupt | 1)) {
        GetKPCR->InterruptRoutine[Index] = (ULONG_PTR)KiUnexpectedExternalInterrupt;
    } else {
        *(ULONG*)Argument1 = FALSE;
    }
    Interrupt->Mode &= INTERRUPT_MODE_MASK;
}

BOOL KeDisconnectInterrupt(PKINTERRUPT Interrupt) {
    ULONG Disconnected;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    KeWaitForSingleObject(&KiConnectInterruptLock, 0, 0, FALSE, NULL);
    Disconnected = Interrupt->Mode >> 7;
    if (Disconnected) {
        KeCallAndWaitForDpcRoutine(KiDisconnectInterruptDpc, Interrupt, Interrupt->Number, &Disconnected, NULL);
        if (Disconnected) {
            HalDisableBusIrql(Interrupt->Irql, Interrupt->Number);
        }
    }
    KeSetEvent(&KiConnectInterruptLock, 1, FALSE);
    return Disconnected;
}
