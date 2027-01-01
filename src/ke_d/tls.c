#include "ke_d/tls.h"

#include <ke_d/dispatcher.h>
#include <ke_d/spinlock.h>

extern KSPIN_LOCK KiTlsSlotBitmapLock;

ULONG KeTlsAlloc(void) {
    KIRQL OldIrql;
    PKPROCESS Process;
    PULONG Word;
    ULONG Bit;
    ULONG Index;

    OldIrql = KfAcquireSpinLock(&KiTlsSlotBitmapLock);
    Process = GetKPCR->CurrentThread->Process;
    Index = ~0UL;
    // A set bit denotes a free slot. Each word is scanned from the high bit.
    for (Word = Process->TlsSlotBitmap; Word < Process->TlsSlotBitmap + 8; Word++) {
        Bit = _CountLeadingZeros(*Word);
        if (Bit != 32) {
            Index = ((Word - Process->TlsSlotBitmap) << 5) + Bit;
            *Word &= ~(1UL << (31 - Bit));
            break;
        }
    }
    KfReleaseSpinLock(&KiTlsSlotBitmapLock, OldIrql);
    return Index;
}

BOOL KeTlsFree(ULONG Index) {
    PKPROCESS Process;
    PKTHREAD Thread;
    KIRQL OldIrql;
    PLIST_ENTRY Entry;

    ASSERT(Index < GetKPCR->CurrentThread->Process->TlsSlotBytes / sizeof(PVOID));
    Process = GetKPCR->CurrentThread->Process;
    // Slot zero is the pointer immediately before TlsData. Clear each thread before reuse.
    OldIrql = KfAcquireSpinLock(&Process->ThreadListLock);
    for (Entry = Process->ThreadListHead.Flink; Entry != &Process->ThreadListHead; Entry = Entry->Flink) {
        Thread = CONTAINING_RECORD(Entry, KTHREAD, ThreadListEntry);
        if (Thread->TlsData) {
            *(Thread->TlsData - (Index + 1)) = NULL;
        }
    }
    KeReleaseSpinLockFromRaisedIrql(&Process->ThreadListLock);
    KeAcquireSpinLockAtRaisedIrql(&KiTlsSlotBitmapLock);
    Process->TlsSlotBitmap[Index / 32] |= 1UL << (31 - Index % 32);
    KfReleaseSpinLock(&KiTlsSlotBitmapLock, OldIrql);
    return TRUE;
}

PVOID KeTlsGetValue(ULONG Index) {
    PVOID* Tls;

    ASSERT(Index < GetKPCR->CurrentThread->Process->TlsSlotBytes / sizeof(PVOID));
    Tls = GetKPCR->TlsData;
    return *(Tls - (Index + 1));
}

BOOL KeTlsSetValue(ULONG Index, PVOID Value) {
    PVOID* Tls;

    ASSERT(Index < GetKPCR->CurrentThread->Process->TlsSlotBytes / sizeof(PVOID));
    Tls = GetKPCR->TlsData;
    *(Tls - (Index + 1)) = Value;
    return TRUE;
}
