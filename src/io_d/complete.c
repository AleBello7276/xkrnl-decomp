#include "complete.h"

#include <ex_d/pool.h>
#include <io_d/irp.h>
#include <ob_d/obmanage.h>

typedef struct _IOP_MINI_COMPLETION_PACKET {
    IOP_COMPLETION_PACKET Header;
    PVOID KeyContext;
    PVOID ApcContext;
    NTSTATUS IoStatus;
    ULONG_PTR IoStatusInformation;
} IOP_MINI_COMPLETION_PACKET;

const OBJECT_TYPE IoCompletionObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, IopDeleteIoCompletion, NULL, &ObDefaultObject, 'pmoC'
};

NTSTATUS NtCreateIoCompletion(HANDLE* IoCompletionHandle, ULONG DesiredAccess,
                              POBJECT_ATTRIBUTES ObjectAttributes, ULONG Count) {
    PKQUEUE IoCompletion;
    HANDLE Handle;
    NTSTATUS Status;

    (void)DesiredAccess;
    Status = ObCreateObject(&IoCompletionObjectType, ObjectAttributes, sizeof(KQUEUE), (PVOID*)&IoCompletion);
    if (NT_SUCCESS(Status)) {
        KeInitializeQueue(IoCompletion, Count);
        Status = ObInsertObject(IoCompletion, ObjectAttributes, 0, &Handle);
        if (NT_SUCCESS(Status)) {
            *IoCompletionHandle = Handle;
        }
    }
    return Status;
}

NTSTATUS NtQueryIoCompletion(HANDLE IoCompletionHandle,
                             PIO_COMPLETION_BASIC_INFORMATION IoCompletionInformation) {
    PKQUEUE IoCompletion;
    NTSTATUS Status;
    LONG QueueDepth;

    Status = ObReferenceObjectByHandle(IoCompletionHandle, &IoCompletionObjectType, (PVOID*)&IoCompletion);
    if (NT_SUCCESS(Status)) {
        QueueDepth = IoCompletion->Header.SignalState;
        ObDereferenceObject(IoCompletion);
        IoCompletionInformation->Depth = QueueDepth;
    }
    return Status;
}

NTSTATUS NtRemoveIoCompletion(HANDLE IoCompletionHandle, PVOID* KeyContext, PVOID* ApcContext,
                              PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER Timeout) {
    PKQUEUE IoCompletion;
    PLARGE_INTEGER TimeoutValue = NULL;
    NTSTATUS Status;
    PLIST_ENTRY Entry;
    IOP_COMPLETION_PACKET* Packet;
    IO_STATUS_BLOCK IoStatus;
    PVOID Key;
    PVOID Context;

    if (Timeout) {
        TimeoutValue = Timeout;
    }
    Status = ObReferenceObjectByHandle(IoCompletionHandle, &IoCompletionObjectType, (PVOID*)&IoCompletion);
    if (NT_SUCCESS(Status)) {
        Entry = KeRemoveQueue(IoCompletion, 0, TimeoutValue);
        if ((NTSTATUS)Entry != STATUS_TIMEOUT && (NTSTATUS)Entry != STATUS_USER_APC) {
            Status = STATUS_SUCCESS;
            Packet = CONTAINING_RECORD(Entry, IOP_COMPLETION_PACKET, ListEntry);
            if (Packet->PacketType == IopCompletionPacketIrp) {
                IRP* Irp = CONTAINING_RECORD(Packet, IRP, CompletionPacket);
                Context = Irp->ApcContext;
                Key = Irp->CompletionKey;
                IoStatus = Irp->IoStatus;
                IoFreeIrp(Irp);
            } else {
                IOP_MINI_COMPLETION_PACKET* Mini = (IOP_MINI_COMPLETION_PACKET*)Packet;
                Context = Mini->ApcContext;
                Key = Mini->KeyContext;
                IoStatus.Status = Mini->IoStatus;
                IoStatus.Information = Mini->IoStatusInformation;
                ExFreePool(Mini);
            }
            *ApcContext = Context;
            *KeyContext = Key;
            *IoStatusBlock = IoStatus;
        } else {
            Status = (NTSTATUS)Entry;
        }
        ObDereferenceObject(IoCompletion);
    }
    return Status;
}

NTSTATUS IoSetIoCompletion(PKQUEUE IoCompletion, PVOID KeyContext, PVOID ApcContext, NTSTATUS IoStatus,
                           ULONG_PTR IoStatusInformation) {
    IOP_MINI_COMPLETION_PACKET* Packet;

    assert(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Packet = ExAllocatePoolWithTag(sizeof(*Packet), ' pcI');
    if (Packet) {
        Packet->KeyContext = KeyContext;
        Packet->ApcContext = ApcContext;
        Packet->IoStatus = IoStatus;
        Packet->IoStatusInformation = IoStatusInformation;
        Packet->Header.PacketType = IopCompletionPacketMini;
        KeInsertQueue(IoCompletion, &Packet->Header.ListEntry);
        return STATUS_SUCCESS;
    }
    return STATUS_INSUFFICIENT_RESOURCES;
}

void IopDeleteIoCompletion(PVOID Object) {
    PLIST_ENTRY First = KeRundownQueue(Object);
    PLIST_ENTRY Entry;
    IOP_COMPLETION_PACKET* Packet;

    if (First) {
        Entry = First;
        do {
            Packet = CONTAINING_RECORD(Entry, IOP_COMPLETION_PACKET, ListEntry);
            Entry = Entry->Flink;
            if (Packet->PacketType == IopCompletionPacketIrp) {
                IoFreeIrp(CONTAINING_RECORD(Packet, IRP, CompletionPacket));
            } else {
                ExFreePool(Packet);
            }
        } while (First != Entry);
    }
}

NTSTATUS NtSetIoCompletion(HANDLE IoCompletionHandle, PVOID KeyContext, PVOID ApcContext, NTSTATUS IoStatus,
                           ULONG_PTR IoStatusInformation) {
    PKQUEUE IoCompletion;
    NTSTATUS Status;

    assert(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Status = ObReferenceObjectByHandle(IoCompletionHandle, &IoCompletionObjectType, (PVOID*)&IoCompletion);
    if (NT_SUCCESS(Status)) {
        Status = IoSetIoCompletion(IoCompletion, KeyContext, ApcContext, IoStatus, IoStatusInformation);
        ObDereferenceObject(IoCompletion);
    }
    return Status;
}
