#include "ob_d/obhandle.h"

#include <ntosrtl/assert.h>
#include <ntosrtl/debug.h>
#include <ke_d/miscc.h>
#include <ob_d/obdir.h>
#include <ob_d/obref.h>

#pragma function(memset)

enum {
    DUPLICATE_CLOSE_SOURCE = 1,
    OB_NOTIFY_CLOSE = 8,
    OB_NOTIFY_BEGIN = 100,
    OB_NOTIFY_END = 101
};

typedef struct _OB_CLOSE_NOTIFICATION {
    ULONG Reserved;
    struct {
        ULONG Operation;
        HANDLE Handle;
        ULONG Reserved0C;
        NTSTATUS Status;
        ULONG Reserved14[5];
    } Data;
} OB_CLOSE_NOTIFICATION;

// Called with the global lock held. Drop both references after unlinking the name.
void ObpDetachNamedObject(PVOID Object, KIRQL OldIrql) {
    const volatile USHORT* Flags = &OBJECT_TO_HEADER(Object)->Flags;
    POBJECT_HEADER_NAME_INFO NameInfo;
    POBJECT_HEADER_NAME_INFO Entry;
    POBJECT_HEADER_NAME_INFO Previous = NULL;
    POBJECT_DIRECTORY Directory;
    ULONG Index;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    ASSERT(*Flags & OB_FLAG_NAMED);
    ASSERT(*Flags & OB_FLAG_ATTACHED);
    NameInfo = (POBJECT_HEADER_NAME_INFO)OBJECT_TO_HEADER(Object) - 1;
    Directory = NameInfo->Directory;
    Index = OBJECT_TO_HEADER(Object)->NameHashIndex;
    Entry = Directory->HashBuckets[Index];
    while (Entry != NameInfo) {
        Previous = Entry;
        Entry = Entry->ChainLink;
        ASSERT(Entry != NULL);
    }
    if (!Previous) {
        Directory->HashBuckets[Index] = Entry->ChainLink;
    } else {
        Previous->ChainLink = Entry->ChainLink;
    }
    NameInfo->ChainLink = NULL;
    NameInfo->Directory = NULL;
    OBJECT_TO_HEADER(Object)->Flags &= ~OB_FLAG_ATTACHED;
    ObpReleaseGlobalLock(OldIrql);
    ObDereferenceObject(Directory);
    ObDereferenceObject(Object);
}

void ObpDecrementObjectHandleCount(PVOID Object, KIRQL OldIrql) {
    POBJECT_HEADER Header;
    ULONG HandleCount;

    ASSERT(OldIrql < DISPATCH_LEVEL);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    Header = OBJECT_TO_HEADER(Object);
    HandleCount = Header->HandleCount;
    ASSERT(HandleCount != 0);
    Header->HandleCount = HandleCount - 1;
    if (Header->Type->CloseProcedure) {
        KeEnterCriticalRegion();
        ObpReleaseGlobalLock(OldIrql);
        Header->Type->CloseProcedure(Object, HandleCount);
        OldIrql = ObpAcquireGlobalLock();
        KeLeaveCriticalRegion();
    }

    // A close callback may have changed the handle count while the lock was released.
    if (Header->HandleCount == 0 && (Header->Flags & OB_FLAG_ATTACHED) &&
        !(Header->Flags & OB_FLAG_PERMANENT)) {
        ObpDetachNamedObject(Object, OldIrql);
    } else {
        ObpReleaseGlobalLock(OldIrql);
    }
    ObDereferenceObject(Object);
}

NTSTATUS NtClose(HANDLE Handle) {
    OB_CLOSE_NOTIFICATION Notification;
    POBJECT_HANDLE_TABLE Table;
    KIRQL OldIrql;
    PVOID Object;
    NTSTATUS Status;

    Notification.Reserved = 0;
    memset(&Notification.Data, 0, sizeof(Notification.Data));
    Notification.Data.Operation = OB_NOTIFY_CLOSE;
    Notification.Data.Handle = Handle;
    if (!KdNotify(OB_NOTIFY_BEGIN, &Notification)) {
        ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
        Table = ObpGetCurrentObjectHandleTable();
        OldIrql = ObpAcquireGlobalLock();
        Object = ObpDestroyObjectHandle(Table, Handle);
        if (Object) {
            ObpDecrementObjectHandleCount(Object, OldIrql);
            Status = STATUS_SUCCESS;
        } else {
            ObpReleaseGlobalLock(OldIrql);
            Status = STATUS_INVALID_HANDLE;
            if (Handle && Handle != (HANDLE)-1) {
                RtlRip(NULL, NULL, "Invalid handle specified");
            }
        }

        Notification.Data.Status = Status;
        KdNotify(OB_NOTIFY_END, &Notification);
    }
    return Notification.Data.Status;
}

void ObpCloseAllTitleHandles(void) {
    KIRQL OldIrql;
    ULONG Handle;
    ULONG Limit;
    PVOID Object;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    OldIrql = ObpAcquireGlobalLock();
    // Block new handles before dropping the lock between closes.
    ObTitleObjectHandleTable.Closing = TRUE;
    Limit = ObTitleObjectHandleTable.NextHandle | 0xF8000000;
    for (Handle = 0xF8000000; Handle < Limit; Handle += sizeof(ULONG_PTR)) {
        Object = ObpDestroyObjectHandle(&ObTitleObjectHandleTable, (HANDLE)Handle);
        if (Object) {
            ObpDecrementObjectHandleCount(Object, OldIrql);
        } else {
            ObpReleaseGlobalLock(OldIrql);
        }
        OldIrql = ObpAcquireGlobalLock();
    }

    ASSERT((LONG)ObTitleObjectHandleTable.HandleCount == 0);
    ASSERT((LONG)ObTitleThreadIdHandleTable.HandleCount == 0);
    ObpInitializeObjectHandleTable(&ObTitleObjectHandleTable, OB_TITLE_PROCESS, 0xF8, TRUE);
    ObpInitializeObjectHandleTable(&ObTitleThreadIdHandleTable, OB_TITLE_PROCESS, 0xF9, TRUE);
    ObpReleaseGlobalLock(OldIrql);
}

NTSTATUS NtDuplicateObject(HANDLE SourceHandle, HANDLE* TargetHandle, ULONG Options) {
    PVOID Object;
    NTSTATUS Status = ObReferenceObjectByHandle(SourceHandle, NULL, &Object);
    if (!NT_SUCCESS(Status)) {
        *TargetHandle = NULL;
        return Status;
    }
    if (Options & DUPLICATE_CLOSE_SOURCE) {
        NtClose(SourceHandle);
    }
    Status = ObOpenObjectByPointer(Object, TargetHandle);
    ObDereferenceObject(Object);
    return Status;
}

void ObMakeTemporaryObject(PVOID Object) {
    KIRQL OldIrql = ObpAcquireGlobalLock();
    POBJECT_HEADER Header = OBJECT_TO_HEADER(Object);
    Header->Flags &= ~OB_FLAG_PERMANENT;
    if (Header->HandleCount == 0 && (Header->Flags & OB_FLAG_ATTACHED)) {
        ObpDetachNamedObject(Object, OldIrql);
    } else {
        ObpReleaseGlobalLock(OldIrql);
    }
}

NTSTATUS NtMakeTemporaryObject(HANDLE Handle) {
    PVOID Object;
    NTSTATUS Status = ObReferenceObjectByHandle(Handle, NULL, &Object);
    if (NT_SUCCESS(Status)) {
        ObMakeTemporaryObject(Object);
        ObDereferenceObject(Object);
    }
    return Status;
}
