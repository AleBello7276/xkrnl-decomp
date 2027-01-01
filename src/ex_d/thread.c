#include "ex_d/thread.h"

#include <ex_d/pool.h>
#include <ex_d/rwlock.h>
#include <ke_d/thredobj.h>

PVOID ExpAllocateThreadObject(ULONG NumberOfBytes, ULONG Tag, ULONG PoolType);
void ExpFreeThreadObject(PVOID Block);

const OBJECT_TYPE ExThreadObjectType = {
    ExpAllocateThreadObject, ExpFreeThreadObject, NULL, NULL, NULL, NULL, 'erhT'
};

LIST_ENTRY ExpThreadRegistrationList = {&ExpThreadRegistrationList, &ExpThreadRegistrationList};

EX_READ_WRITE_LOCK ExpThreadRegistrationListLock = {
    -1, 0, 0, 0,
    {{SynchronizationEvent, 0, {0}, FALSE, 0,
      {&ExpThreadRegistrationListLock.WriterEvent.Header.WaitListHead,
       &ExpThreadRegistrationListLock.WriterEvent.Header.WaitListHead}}},
    {{5, 0, {0}, FALSE, 0,
      {&ExpThreadRegistrationListLock.ReaderSemaphore.Header.WaitListHead,
       &ExpThreadRegistrationListLock.ReaderSemaphore.Header.WaitListHead}}, 0x7FFFFFFF},
    0
};

// Small pool blocks need an extra eight bytes to align the thread object to 16 bytes.
PVOID ExpAllocateThreadObject(ULONG NumberOfBytes, ULONG Tag, ULONG PoolType) {
    PVOID Block;

    if (NumberOfBytes <= 0xFD8) {
        NumberOfBytes += 8;
    }
    Block = ExAllocatePoolTypeWithTag(NumberOfBytes, Tag, PoolType);
    if ((ULONG_PTR)Block & 0xFFF) {
        Block = (UCHAR*)Block + 8;
    }
    return Block;
}

void ExpFreeThreadObject(PVOID Block) {
    if ((ULONG_PTR)Block & 0xFFF) {
        Block = (UCHAR*)Block - 8;
    }
    ExFreePool(Block);
}

NTSTATUS NtResumeThread(HANDLE ThreadHandle, PULONG PreviousSuspendCount) {
    NTSTATUS Status;
    PVOID Object;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Status = ObReferenceObjectByHandle(ThreadHandle, &ExThreadObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKTHREAD Thread = Object;
        ULONG Count = KeResumeThread(Thread);
        ObDereferenceObject(Thread);
        if (PreviousSuspendCount) {
            *PreviousSuspendCount = Count;
        }
    }
    return Status;
}

void ExCallThreadNotificationRoutines(PKTHREAD Thread, BOOLEAN Create) {
    PLIST_ENTRY Entry;
    PEX_THREAD_REGISTRATION Registration;

    if (ExpThreadRegistrationList.Flink != &ExpThreadRegistrationList) {
        ExAcquireReadWriteLockShared(&ExpThreadRegistrationListLock);
        Entry = ExpThreadRegistrationList.Flink;
        while (Entry != &ExpThreadRegistrationList) {
            Registration = CONTAINING_RECORD(Entry, EX_THREAD_REGISTRATION, ListEntry);
            Registration->NotificationRoutine(Registration, Thread, Create);
            Entry = Registration->ListEntry.Flink;
        }
        ExReleaseReadWriteLock(&ExpThreadRegistrationListLock);
    }
}

static __forceinline void ExpInsertThreadRegistration(PLIST_ENTRY Position, PEX_THREAD_REGISTRATION Registration) {
    PLIST_ENTRY Previous = Position->Blink;

    Registration->ListEntry.Flink = Position;
    Registration->ListEntry.Blink = Previous;
    Previous->Flink = &Registration->ListEntry;
    Position->Blink = &Registration->ListEntry;
}

void ExRegisterThreadNotification(PEX_THREAD_REGISTRATION Registration, ULONG Register) {
    PLIST_ENTRY Entry;
    PEX_THREAD_REGISTRATION Current;

    ExAcquireReadWriteLockExclusive(&ExpThreadRegistrationListLock);
    if (Register) {
        for (Entry = ExpThreadRegistrationList.Flink; Entry != &ExpThreadRegistrationList; Entry = Entry->Flink) {
            Current = CONTAINING_RECORD(Entry, EX_THREAD_REGISTRATION, ListEntry);
            if (Registration->Priority > Current->Priority) {
                ExpInsertThreadRegistration(Entry, Registration);
                break;
            }
        }
        if (Entry == &ExpThreadRegistrationList) {
            ExpInsertThreadRegistration(Entry, Registration);
        }
    } else {
        for (Entry = ExpThreadRegistrationList.Flink; Entry != &ExpThreadRegistrationList; Entry = Entry->Flink) {
            Current = CONTAINING_RECORD(Entry, EX_THREAD_REGISTRATION, ListEntry);
            if (Registration == Current) {
                RemoveEntryList(&Registration->ListEntry);
                break;
            }
        }
    }
    ExReleaseReadWriteLock(&ExpThreadRegistrationListLock);
}
