#include "fsapi.h"

#include <io_d/internal.h>
#include <ke_d/miscc.h>
#include <ke_d/wait.h>
#include <ntosrtl/debug.h>
#include <ob_d/obhandle.h>

#pragma function(memset)

NTSTATUS NtQueryInformationFile(HANDLE Handle, PIO_STATUS_BLOCK IoStatus, PVOID Information,
                                ULONG Length, ULONG InformationClass);
NTSTATUS IopReadWriteFile(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                          PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset,
                          ULONG MajorFunction, bool ScatterGather);

void IopFsServiceCleanup5(PFILE_OBJECT File, bool Locked, PKEVENT Event, PIRP Irp) {
    if (Irp) {
        IoFreeIrp(Irp);
    }
    if (Event) {
        ObDereferenceObject(Event);
    }
    if (File) {
        if (Locked) {
            IopReleaseFileObjectLock(File);
        }
        ObDereferenceObject(File);
    }
    KeLeaveCriticalRegion();
}

void IopFsServiceCleanup3(PFILE_OBJECT File, bool Locked) {
    if (File) {
        if (Locked) {
            IopReleaseFileObjectLock(File);
        }
        ObDereferenceObject(File);
    }
    KeLeaveCriticalRegion();
}

NTSTATUS IopSynchronousServiceTail(PDEVICE_OBJECT Device, PIRP Irp, PFILE_OBJECT File,
                                   bool Deferred, bool Synchronous) {
    NTSTATUS Status;
    KIRQL OldIrql;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    IoQueueThreadIrp(Irp);
    Status = IoCallDriver(Device, Irp);
    if (Deferred && Status != STATUS_PENDING) {
        ASSERT(!Irp->PendingReturned);
        OldIrql = KfRaiseIrql(APC_LEVEL);
        IopCompleteRequest(&Irp->Apc, NULL, NULL, (PVOID*)&File, NULL);
        KfLowerIrql(OldIrql);
    }
    if (Synchronous) {
        if (Status == STATUS_PENDING) {
            KeWaitForSingleObject(&File->Event, 0, 0, FALSE, NULL);
            Status = File->FinalStatus;
        }
        IopReleaseFileObjectLock(File);
    }
    KeLeaveCriticalRegion();
    return Status;
}

NTSTATUS IopSynchronousApiServiceTail(NTSTATUS Status, PKEVENT Event, PVOID Reserved,
                                      PIO_STATUS_BLOCK LocalStatus, PIO_STATUS_BLOCK IoStatus) {
    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    if (Status == STATUS_PENDING) {
        KeWaitForSingleObject(Event, 0, 0, FALSE, NULL);
        Status = LocalStatus->Status;
    }
    *IoStatus = *LocalStatus;
    return Status;
}

typedef struct _IOP_FILE_NOTIFICATION {
    ULONG Reserved;
    ULONG Operation;
    HANDLE File;
    POBJECT_ATTRIBUTES Attributes;
    NTSTATUS Status;
    ULONG Length;
    PLARGE_INTEGER Offset;
    PIO_STATUS_BLOCK IoStatus;
    PVOID Context;
    ULONG Options;
} IOP_FILE_NOTIFICATION;

enum { IopBeforeFileOperation = 100, IopAfterFileOperation = 101 };

static __forceinline void IopInitializeFileNotification(IOP_FILE_NOTIFICATION* Info) {
    Info->Reserved = 0;
    memset(&Info->Operation, 0, sizeof(*Info) - offsetof(IOP_FILE_NOTIFICATION, Operation));
}

// The target uses r31 for FileHandle and r30 for zero. This build exchanges them.
NTSTATUS NtCreateFile(HANDLE* FileHandle, ULONG Access, POBJECT_ATTRIBUTES Attributes,
                      PIO_STATUS_BLOCK IoStatus, PLARGE_INTEGER AllocationSize, ULONG FileAttributes,
                      ULONG ShareAccess, ULONG Disposition, ULONG CreateOptions) {
    IOP_FILE_NOTIFICATION Info;

    IopInitializeFileNotification(&Info);

    Info.Attributes = Attributes;
    Info.IoStatus = IoStatus;
    Info.Operation = 0;
    Info.Options = CreateOptions;
    if (!KdNotify(IopBeforeFileOperation, &Info)) {
        ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
        Info.Status = IoCreateFile(FileHandle, Access, Attributes, IoStatus, AllocationSize, FileAttributes,
                                   ShareAccess, Disposition, CreateOptions, 0);
        Info.File = *FileHandle;
        KdNotify(IopAfterFileOperation, &Info);
    }
    return Info.Status;
}

NTSTATUS NtOpenFile(HANDLE* FileHandle, ULONG Access, POBJECT_ATTRIBUTES Attributes, PIO_STATUS_BLOCK IoStatus,
                    ULONG ShareAccess, ULONG OpenOptions) {
    IOP_FILE_NOTIFICATION Info;

    IopInitializeFileNotification(&Info);

    Info.Operation = 1;
    Info.Attributes = Attributes;
    Info.IoStatus = IoStatus;
    Info.Options = OpenOptions;
    if (!KdNotify(IopBeforeFileOperation, &Info)) {
        ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
        Info.Status = IoCreateFile(FileHandle, Access, Attributes, IoStatus, NULL, 0, ShareAccess, 1,
                                   OpenOptions, 0);
        Info.File = *FileHandle;
        KdNotify(IopAfterFileOperation, &Info);
    }
    return Info.Status;
}

static __forceinline NTSTATUS IopNotifyReadWrite(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                                                PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length,
                                                PLARGE_INTEGER Offset, ULONG Operation, ULONG MajorFunction,
                                                bool ScatterGather) {
    IOP_FILE_NOTIFICATION Info;

    IopInitializeFileNotification(&Info);

    Info.Operation = Operation;
    Info.File = File;
    Info.Context = Context;
    Info.Length = Length;
    Info.Offset = Offset;
    Info.IoStatus = IoStatus;
    if (!KdNotify(IopBeforeFileOperation, &Info)) {
        Info.Status = IopReadWriteFile(File, Event, Apc, Context, IoStatus, Buffer, Length, Offset,
                                      MajorFunction, ScatterGather);
        KdNotify(IopAfterFileOperation, &Info);
    }
    return Info.Status;
}

NTSTATUS NtReadFile(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                    PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset) {
    return IopNotifyReadWrite(File, Event, Apc, Context, IoStatus, Buffer, Length, Offset, 3, 2, FALSE);
}

NTSTATUS NtWriteFile(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                     PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset) {
    return IopNotifyReadWrite(File, Event, Apc, Context, IoStatus, Buffer, Length, Offset, 4, 3, FALSE);
}

NTSTATUS NtReadFileScatter(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                           PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset) {
    return IopNotifyReadWrite(File, Event, Apc, Context, IoStatus, Buffer, Length, Offset, 5, 2, TRUE);
}

NTSTATUS NtWriteFileGather(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                           PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset) {
    return IopNotifyReadWrite(File, Event, Apc, Context, IoStatus, Buffer, Length, Offset, 6, 3, TRUE);
}

bool IopCancelIoRequests(PFILE_OBJECT File, PIO_STATUS_BLOCK IoStatus) {
    KIRQL OldIrql = KeRaiseIrqlToDpcLevel();
    PLIST_ENTRY Head = &GetKPCR->CurrentThread->IrpList;
    PLIST_ENTRY Entry;
    bool Found = FALSE;

    for (Entry = Head->Flink; Entry != Head; Entry = Entry->Flink) {
        PIRP Irp = CONTAINING_RECORD(Entry, IRP, ThreadListEntry);
        if (Irp->OriginalFileObject == File && (!IoStatus || Irp->UserIosb == IoStatus)) {
            IopCancelIrp(Irp);
            Found = TRUE;
        }
    }
    KfLowerIrql(OldIrql);
    return Found;
}

NTSTATUS NtCancelIoFileEx(HANDLE FileHandle, PIO_STATUS_BLOCK IoStatus) {
    PVOID Object;
    PFILE_OBJECT File;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    KeEnterCriticalRegion();
    Status = ObReferenceObjectByHandle(FileHandle, &IoFileObjectType, &Object);
    File = Object;
    if (NT_SUCCESS(Status)) {
        Status = IopCancelIoRequests(File, IoStatus) ? STATUS_SUCCESS : STATUS_NOT_FOUND;
        ObDereferenceObject(File);
    }
    KeLeaveCriticalRegion();
    return Status;
}

NTSTATUS NtQueryFullAttributesFile(POBJECT_ATTRIBUTES Attributes, PVOID Information) {
    HANDLE Handle;
    IO_STATUS_BLOCK IoStatus;
    NTSTATUS Status;

    Status = NtOpenFile(&Handle, 0x80, Attributes, &IoStatus, 7, 0);
    if (NT_SUCCESS(Status)) {
        Status = NtQueryInformationFile(Handle, &IoStatus, Information, 0x38, 0x22);
        NtClose(Handle);
    }
    return Status;
}
