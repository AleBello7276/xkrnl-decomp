#include "internal.h"

#include <ke_d/apcobj.h>
#include <ke_d/wait.h>

#define NT_ERROR(Status) (((ULONG)(Status) & 0xC0000000) == 0xC0000000)
#define FO_SYNCHRONOUS_IO 0x01
#define IRP_SYNCHRONOUS_API 0x02
#define IRP_CREATE_OPERATION 0x04

void IopAcquireFileObjectLock(FILE_OBJECT* FileObject) {
    if (_InterlockedIncrement(&FileObject->LockCount) != 0) {
        KeWaitForSingleObject(&FileObject->Lock, 0, 0, FALSE, NULL);
    }
    __lwsync();
}

void IopReleaseFileObjectLock(FILE_OBJECT* FileObject) {
    if (_InterlockedDecrement(&FileObject->LockCount) >= 0) {
        KeSetEvent(&FileObject->Lock, 0, FALSE);
    }
    __lwsync();
}

void IopUserRundown(PKAPC Apc) {
    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    IoFreeIrp(CONTAINING_RECORD(Apc, IRP, Apc));
}

void IopCompleteDelete(DEVICE_OBJECT* DeviceObject, KIRQL OldIrql) {
    ASSERT(DeviceObject->ReferenceCount == 0);
    ASSERT(DeviceObject->DeletePending);
    ASSERT(!DeviceObject->MountedDevice || DeviceObject->MountedDevice == DeviceObject);
    IoReleaseDeviceObjectLock(OldIrql);
    if (DeviceObject->DriverObject->DriverDeleteDevice) {
        DeviceObject->DriverObject->DriverDeleteDevice(DeviceObject);
    } else {
        ObDereferenceObject(DeviceObject);
    }
}

void IopDecrementDeviceObjectRef(DEVICE_OBJECT* DeviceObject) {
    KIRQL OldIrql = IoAcquireDeviceObjectLock();

    assert(DeviceObject->ReferenceCount > 0);
    if (--DeviceObject->ReferenceCount == 0 && DeviceObject->DeletePending) {
        IopCompleteDelete(DeviceObject, OldIrql);
    } else {
        IoReleaseDeviceObjectLock(OldIrql);
    }
}

void IopCancelIrp(IRP* Irp) {
    PIOP_CANCEL_ROUTINE CancelRoutine;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    IoAcquireCancelSpinLock();
    Irp->Cancel = TRUE;
    __sync();
    CancelRoutine = (PIOP_CANCEL_ROUTINE)_InterlockedExchange((volatile LONG*)&Irp->CancelRoutine, 0);
    // A registered cancel routine releases the spin lock itself.
    if (CancelRoutine) {
        CancelRoutine(Irp->CurrentStackLocation->DeviceObject, Irp);
    } else {
        IoReleaseCancelSpinLock();
    }
}

void IopCompleteRequest(PKAPC Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* NormalContext,
                        PVOID* SystemArgument1, PVOID* SystemArgument2) {
    IRP* Irp = CONTAINING_RECORD(Apc, IRP, Apc);
    FILE_OBJECT* FileObject = *SystemArgument1;
    PKTHREAD Thread = GetKPCR->CurrentThread;
    PKQUEUE Port;
    PVOID Key;
    bool CreateOperation;

    (void)NormalRoutine;
    (void)NormalContext;
    (void)SystemArgument2;
    assert(Irp->IoStatus.Status != -1);

    if (!NT_ERROR(Irp->IoStatus.Status) ||
        (Irp->PendingReturned && !(Irp->Flags & IRP_SYNCHRONOUS_API) &&
         (!FileObject || !(FileObject->Flags & FO_SYNCHRONOUS_IO)))) {
        if (FileObject && FileObject->CompletionContext) {
            Port = FileObject->CompletionContext->Port;
            Key = FileObject->CompletionContext->Key;
        } else {
            Port = NULL;
            Key = NULL;
        }

        // Publish the transfer count before the status can be observed by a waiter.
        Irp->UserIosb->Information = Irp->IoStatus.Information;
        __sync();
        Irp->UserIosb->Status = Irp->IoStatus.Status;
        CreateOperation = false;

        if (Irp->UserEvent) {
            KeSetEvent(Irp->UserEvent, 0, FALSE);
            if (FileObject) {
                if (!(Irp->Flags & IRP_SYNCHRONOUS_API)) {
                    ObDereferenceObject(Irp->UserEvent);
                }
                if (FileObject->Flags & FO_SYNCHRONOUS_IO) {
                    KeSetEvent(&FileObject->Event, 0, FALSE);
                    FileObject->FinalStatus = Irp->IoStatus.Status;
                }
            }
        } else if (FileObject) {
            KeSetEvent(&FileObject->Event, 0, FALSE);
            FileObject->FinalStatus = Irp->IoStatus.Status;
        }

        if (FileObject && (Irp->Flags & IRP_CREATE_OPERATION)) {
            Irp->UserApcRoutine = NULL;
            CreateOperation = true;
        }

        RemoveEntryList(&Irp->ThreadListEntry);
        InitializeListHead(&Irp->ThreadListEntry);
        if (Irp->UserApcRoutine) {
            // The low bit of the routine pointer selects the APC mode.
            KeInitializeApc(&Irp->Apc, Thread, (PKKERNEL_ROUTINE)IopUserRundown, IopUserRundown,
                            (PKNORMAL_ROUTINE)((ULONG_PTR)Irp->UserApcRoutine & ~3),
                            (UCHAR)((ULONG_PTR)Irp->UserApcRoutine & 1), Irp->ApcContext);
            KeInsertQueueApc(&Irp->Apc, Irp->UserIosb, NULL, 2);
        } else if (Port && Irp->ApcContext) {
            Irp->CompletionKey = Key;
            Irp->CompletionPacket.PacketType = IopCompletionPacketIrp;
            KeInsertQueue(Port, &Irp->CompletionPacket.ListEntry);
        } else {
            IoFreeIrp(Irp);
        }

        if (FileObject && !CreateOperation) {
            ObDereferenceObject(FileObject);
        }
    } else {
        if (Irp->PendingReturned && FileObject) {
            if (Irp->Flags & IRP_SYNCHRONOUS_API) {
                *Irp->UserIosb = Irp->IoStatus;
                if (Irp->UserEvent) {
                    KeSetEvent(Irp->UserEvent, 0, FALSE);
                } else {
                    KeSetEvent(&FileObject->Event, 0, FALSE);
                }
            } else {
                FileObject->FinalStatus = Irp->IoStatus.Status;
                KeSetEvent(&FileObject->Event, 0, FALSE);
            }
        }
        if (FileObject && !(Irp->Flags & IRP_CREATE_OPERATION)) {
            ObDereferenceObject(FileObject);
        }
        if (Irp->UserEvent && FileObject && !(Irp->Flags & IRP_SYNCHRONOUS_API)) {
            ObDereferenceObject(Irp->UserEvent);
        }
        RemoveEntryList(&Irp->ThreadListEntry);
        InitializeListHead(&Irp->ThreadListEntry);
        IoFreeIrp(Irp);
    }
}
