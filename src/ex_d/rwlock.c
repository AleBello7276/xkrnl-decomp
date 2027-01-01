#include "ex_d/rwlock.h"

#include <ke_d/spinlock.h>
#include <ke_d/wait.h>

enum { ReadWriteLockWait = 7 };

void ExAcquireReadWriteLockExclusive(PEX_READ_WRITE_LOCK Lock) {
    KIRQL OldIrql = KfAcquireSpinLock(&Lock->SpinLock);

    ASSERT(OldIrql < DISPATCH_LEVEL);
    if (++Lock->LockCount != 0) {
        ++Lock->WritersWaitingCount;
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
        KeWaitForSingleObject(&Lock->WriterEvent, ReadWriteLockWait, 0, FALSE, NULL);
    } else {
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    }
}

// The original uses r30 for the spin lock and r29 for the result. This build swaps them.
BOOLEAN ExTryToAcquireReadWriteLockExclusive(PEX_READ_WRITE_LOCK Lock) {
    KIRQL OldIrql = KfAcquireSpinLock(&Lock->SpinLock);

    ASSERT(OldIrql < DISPATCH_LEVEL);
    if (Lock->LockCount < 0) {
        Lock->LockCount = 0;
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
        return TRUE;
    }
    KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    return FALSE;
}

void ExAcquireReadWriteLockShared(PEX_READ_WRITE_LOCK Lock) {
    ULONG Readers;
    KIRQL OldIrql = KfAcquireSpinLock(&Lock->SpinLock);

    ASSERT(OldIrql < DISPATCH_LEVEL);
    ++Lock->LockCount;
    // This build hoists the reader count load above the increment while the spin lock is held.
    Readers = Lock->ReadersEntryCount;
    if (Lock->LockCount != 0 && (Readers == 0 || Lock->WritersWaitingCount != 0)) {
        ++Lock->ReadersWaitingCount;
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
        KeWaitForSingleObject(&Lock->ReaderSemaphore, ReadWriteLockWait, 0, FALSE, NULL);
    } else {
        Lock->ReadersEntryCount = Readers + 1;
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    }
}

BOOLEAN ExTryToAcquireReadWriteLockShared(PEX_READ_WRITE_LOCK Lock) {
    BOOLEAN Acquired;
    KIRQL OldIrql = KfAcquireSpinLock(&Lock->SpinLock);

    ASSERT(OldIrql < DISPATCH_LEVEL);
    // The original places the contended checks after the epilogue and branches back on success.
    if (Lock->LockCount < 0 || (Lock->ReadersEntryCount > 0 && Lock->WritersWaitingCount == 0)) {
        ++Lock->LockCount;
        ++Lock->ReadersEntryCount;
        Acquired = TRUE;
    } else {
        Acquired = FALSE;
    }
    KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    return Acquired;
}

static __forceinline void ExpWakeWriter(PEX_READ_WRITE_LOCK Lock, KIRQL OldIrql) {
    --Lock->WritersWaitingCount;
    KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    KeSetEvent(&Lock->WriterEvent, 1, FALSE);
}

void ExReleaseReadWriteLock(PEX_READ_WRITE_LOCK Lock) {
    ULONG Readers;
    KIRQL OldIrql = KfAcquireSpinLock(&Lock->SpinLock);

    ASSERT(OldIrql <= DISPATCH_LEVEL);
    if (--Lock->LockCount >= 0) {
        if (Lock->ReadersEntryCount != 0) {
            if (--Lock->ReadersEntryCount != 0) {
                KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
            } else {
                ExpWakeWriter(Lock, OldIrql);
            }
        } else if (Lock->ReadersWaitingCount == 0) {
            ExpWakeWriter(Lock, OldIrql);
        } else {
            Readers = Lock->ReadersWaitingCount;
            Lock->ReadersEntryCount = Readers;
            Lock->ReadersWaitingCount = 0;
            KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
            KeReleaseSemaphore(&Lock->ReaderSemaphore, 1, Readers, FALSE);
        }
    } else {
        Lock->ReadersEntryCount = 0;
        KfReleaseSpinLock(&Lock->SpinLock, OldIrql);
    }
}

void ExInitializeReadWriteLock(PEX_READ_WRITE_LOCK Lock) {
    PKEVENT Event = &Lock->WriterEvent;

    Lock->LockCount = -1;
    Lock->WritersWaitingCount = 0;
    Lock->ReadersWaitingCount = 0;
    Lock->ReadersEntryCount = 0;
    Lock->SpinLock = 0;
    Event->Header.Type = SynchronizationEvent;
    Event->Header.SignalState = 0;
    InitializeListHead(&Event->Header.WaitListHead);
    KeInitializeSemaphore(&Lock->ReaderSemaphore, 0, 0x7FFFFFFF);
}
