#pragma once

#include <ke_d/eventobj.h>
#include <ke_d/semphobj.h>

typedef struct _EX_READ_WRITE_LOCK {
    LONG LockCount;
    ULONG WritersWaitingCount;
    ULONG ReadersWaitingCount;
    ULONG ReadersEntryCount;
    KEVENT WriterEvent;
    KSEMAPHORE ReaderSemaphore;
    KSPIN_LOCK SpinLock;
} EX_READ_WRITE_LOCK, *PEX_READ_WRITE_LOCK;

void ExAcquireReadWriteLockExclusive(PEX_READ_WRITE_LOCK Lock);
BOOLEAN ExTryToAcquireReadWriteLockExclusive(PEX_READ_WRITE_LOCK Lock);
void ExAcquireReadWriteLockShared(PEX_READ_WRITE_LOCK Lock);
BOOLEAN ExTryToAcquireReadWriteLockShared(PEX_READ_WRITE_LOCK Lock);
void ExReleaseReadWriteLock(PEX_READ_WRITE_LOCK Lock);
void ExInitializeReadWriteLock(PEX_READ_WRITE_LOCK Lock);
