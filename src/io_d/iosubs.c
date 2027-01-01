#include "io_d/irp.h"

#include <ex_d/pool.h>
#include <io_d/internal.h>
#include <ke_d/apcobj.h>
#include <ke_d/miscc.h>
#include <ke_d/spinlock.h>
#include <ke_d/wait.h>
#include <ob_d/obhandle.h>
#include <ob_d/obref.h>

#pragma function(memset)

enum { IO_TYPE_DEVICE = 3, IO_TYPE_IRP = 6, IO_TYPE_OPEN_PACKET = 8 };
enum { DO_DIRECT_IO = 4, DO_DEVICE_HAS_NAME = 8, DO_DEVICE_INITIALIZING = 0x10 };
enum { IRP_MJ_READ = 3, IRP_MJ_FLUSH_BUFFERS = 6, IRP_MJ_DEVICE_CONTROL = 9 };
enum { IRP_BUFFER_LOCKED = 0x20, IRP_SEGMENT_ARRAY = 0x40 };
enum { START_IO_PENDING = 1, START_IO_BY_KEY = 2 };
enum { NO_MORE_IRP_STACK_LOCATIONS = 0x35, MULTIPLE_IRP_COMPLETE_REQUESTS = 0x44 };

extern KSPIN_LOCK IopCancelSpinLock;
extern KSPIN_LOCK IopDeviceObjectLock;

void MmLockUnlockBufferPages(PVOID Buffer, ULONG Length, BOOLEAN Unlock);

void IoAcquireCancelSpinLock(void) {
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&IopCancelSpinLock);
}

void IoReleaseCancelSpinLock(void) {
    KeReleaseSpinLockFromRaisedIrql(&IopCancelSpinLock);
}

KIRQL IoAcquireDeviceObjectLock(void) {
    return KfAcquireSpinLock(&IopDeviceObjectLock);
}

void IoReleaseDeviceObjectLock(KIRQL OldIrql) {
    KfReleaseSpinLock(&IopDeviceObjectLock, OldIrql);
}

NTSTATUS IoCallDriver(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    PIO_STACK_LOCATION Stack;
    PDRIVER_DISPATCH Dispatch;
    ULONG Disable;
    NTSTATUS Status;

    ASSERT(Irp->Type == IO_TYPE_IRP);
    if (--Irp->CurrentLocation <= 0) {
        KeBugCheckEx(NO_MORE_IRP_STACK_LOCATIONS, (ULONG_PTR)Irp, 0, 0, 0);
    }
    Stack = --Irp->CurrentStackLocation;
    Irp->CurrentStackLocation->DeviceObject = DeviceObject;
    Dispatch = DeviceObject->DriverObject->MajorFunction[Stack->MajorFunction];
    Disable = GetKPCR->CurrentThread->KernelApcDisable;
    Status = Dispatch(DeviceObject, Irp);
    ASSERT(GetKPCR->CurrentThread->KernelApcDisable == Disable);
    return Status;
}

void IoCancelThreadIo(PKTHREAD Thread) {
    KIRQL OldIrql;
    PLIST_ENTRY Entry;
    LARGE_INTEGER Interval;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    OldIrql = KeRaiseIrqlToDpcLevel();
    for (Entry = Thread->IrpList.Flink; Entry != &Thread->IrpList; Entry = Entry->Flink) {
        IopCancelIrp(CONTAINING_RECORD(Entry, IRP, ThreadListEntry));
    }
    while (Thread->IrpList.Flink != &Thread->IrpList) {
        KfLowerIrql(OldIrql);
        Interval.QuadPart = -1000000;
        KeDelayExecutionThread(0, FALSE, &Interval);
        OldIrql = KeRaiseIrqlToDpcLevel();
    }
    KfLowerIrql(OldIrql);
}

void MmUnlockAndUnmapSegmentArray(PVOID Buffer);

enum { SL_PENDING_RETURNED = 1, SL_INVOKE_ON_CANCEL = 0x20, SL_INVOKE_ON_SUCCESS = 0x40,
       SL_INVOKE_ON_ERROR = 0x80 };
enum { IRP_SYNCHRONOUS_PAGING_IO = 8, IRP_DEFER_IO_COMPLETION = 0x10 };

static __forceinline void IopClearStackLocation(PIO_STACK_LOCATION Stack) {
    Stack->MinorFunction = 0;
    Stack->Flags = 0;
    Stack->Control = 0;
    Stack->Parameters.Arguments[0] = 0;
    Stack->Parameters.Arguments[1] = 0;
    Stack->Parameters.Arguments[2] = 0;
    Stack->Parameters.Arguments[3] = 0;
    Stack->FileObject = NULL;
}

void IoCompleteRequest(PVOID Request, DWORD Priority) {
    PIRP Irp = Request;
    PIO_STACK_LOCATION Stack;
    PDEVICE_OBJECT DeviceObject;
    PFILE_OBJECT FileObject;
    CHAR Location;
    volatile IRP* Check = Irp;

    if (Check->CurrentLocation > (CHAR)(Check->StackCount + 1) || Check->Type != IO_TYPE_IRP) {
        KeBugCheckEx(MULTIPLE_IRP_COMPLETE_REQUESTS, (ULONG_PTR)Irp, 0x2E3, 0, 0);
    }
    ASSERT(Check->IoStatus.Status != STATUS_PENDING);
    ASSERT(Irp->IoStatus.Status != -1);

    // Advance before the callback so it sees the caller's stack location.
    Stack = Irp->CurrentStackLocation;
    Location = ++Irp->CurrentLocation;
    ++Irp->CurrentStackLocation;
    while (Location <= (CHAR)(Irp->StackCount + 1)) {
        Irp->PendingReturned = Stack->Control & SL_PENDING_RETURNED;
        if ((NT_SUCCESS(Irp->IoStatus.Status) && (Stack->Control & SL_INVOKE_ON_SUCCESS)) ||
            (!NT_SUCCESS(Irp->IoStatus.Status) && (Stack->Control & SL_INVOKE_ON_ERROR)) ||
            (Irp->Cancel && (Stack->Control & SL_INVOKE_ON_CANCEL))) {
            IopClearStackLocation(Stack);
            if (Irp->CurrentLocation == (CHAR)(Irp->StackCount + 1)) {
                DeviceObject = NULL;
            } else {
                DeviceObject = Irp->CurrentStackLocation->DeviceObject;
            }
            if (Stack->CompletionRoutine(DeviceObject, Irp, Stack->Context) == STATUS_MORE_PROCESSING_REQUIRED) {
                return;
            }
        } else {
            if (Irp->PendingReturned && Irp->CurrentLocation <= Irp->StackCount) {
                Irp->CurrentStackLocation->Control |= SL_PENDING_RETURNED;
            }
            IopClearStackLocation(Stack);
        }
        ++Stack;
        Location = ++Irp->CurrentLocation;
        ++Irp->CurrentStackLocation;
    }

    if (Irp->Flags & IRP_SYNCHRONOUS_PAGING_IO) {
        *Irp->UserIosb = Irp->IoStatus;
        KeSetEvent(Irp->UserEvent, (CHAR)Priority, FALSE);
        return;
    }
    if (Irp->Flags & IRP_BUFFER_LOCKED) {
        MmLockUnlockBufferPages(Irp->UserBuffer, Irp->LockedBufferLength, TRUE);
    } else if (Irp->Flags & IRP_SEGMENT_ARRAY) {
        MmUnlockAndUnmapSegmentArray(Irp->UserBuffer);
    }
    if ((Irp->Flags & IRP_DEFER_IO_COMPLETION) && !Irp->PendingReturned) {
        return;
    }
    // Initializing the APC overwrites the IRP tail, including OriginalFileObject.
    FileObject = Irp->OriginalFileObject;
    KeInitializeApc(&Irp->Apc, Irp->Thread, IopCompleteRequest, NULL, NULL, 0, NULL);
    KeInsertQueueApc(&Irp->Apc, FileObject, NULL, (CHAR)Priority);
}

NTSTATUS IoCreateDevice(PDRIVER_OBJECT DriverObject, ULONG DeviceExtensionSize, PANSI_STRING DeviceName,
                        ULONG DeviceType, ULONG Attributes, PDEVICE_OBJECT* DeviceObject) {
    OBJECT_ATTRIBUTES ObjectAttributes;
    PDEVICE_OBJECT Device;
    HANDLE Handle;
    ULONG Size;
    ULONG Padding;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    if (DeviceName) {
        Attributes |= 0x10;
    }
    if (!(Attributes & 0x1000)) {
        Attributes |= 0x2000;
    }
    ObjectAttributes.Attributes = Attributes;
    ObjectAttributes.ObjectName = DeviceName;
    ObjectAttributes.RootDirectory = NULL;
    Padding = DeviceExtensionSize & 7;
    if (Padding) {
        Padding = 8 - Padding;
    }
    Size = sizeof(DEVICE_OBJECT) + DeviceExtensionSize + Padding;
    Status = ObCreateObject(&IoDeviceObjectType, &ObjectAttributes, Size, (PVOID*)&Device);
    if (NT_SUCCESS(Status)) {
        memset(Device, 0, Size);
        Device->Type = IO_TYPE_DEVICE;
        Device->Size = (USHORT)(sizeof(DEVICE_OBJECT) + DeviceExtensionSize);
        ASSERT(DeviceType == (UCHAR)DeviceType);
        Device->DeviceType = (UCHAR)DeviceType;
        {
            PKEVENT Lock = &Device->DeviceLock;
            Lock->Header.Type = SynchronizationEvent;
            Lock->Header.SignalState = 1;
            InitializeListHead(&Lock->Header.WaitListHead);
        }
        // Devices that can host a mounted volume start without a mounted device.
        if (DeviceType == 7 || DeviceType == 0x3A || DeviceType == 0x3E || DeviceType == 0x2D ||
            DeviceType == 2 || DeviceType == 0x3C || DeviceType == 0x3D || DeviceType == 0x24 ||
            DeviceType == 0x40 || DeviceType == 0x41 || DeviceType == 0x42 || DeviceType == 0x43 ||
            DeviceType == 0x44 || DeviceType == 0x45 || DeviceType == 0x46 || DeviceType == 0x48 ||
            DeviceType == 0x49) {
            Device->MountedDevice = NULL;
        } else {
            Device->MountedDevice = Device;
        }
        Device->AlignmentRequirement = 0;
        Device->Flags = DO_DEVICE_INITIALIZING;
        if (DeviceName) {
            Device->Flags |= DO_DEVICE_HAS_NAME;
        }
        if (DeviceExtensionSize) {
            Device->DeviceExtension = Device + 1;
        } else {
            Device->DeviceExtension = NULL;
        }
        Device->StackSize = 1;
        KeInitializeDeviceQueue(&Device->DeviceQueue);
        Status = ObInsertObject(Device, &ObjectAttributes, 1, &Handle);
        if (NT_SUCCESS(Status)) {
            Device->DriverObject = DriverObject;
            NtClose(Handle);
        } else {
            Device = NULL;
        }
    } else {
        Device = NULL;
    }
    *DeviceObject = Device;
    return Status;
}

typedef struct _OPEN_PACKET {
    USHORT Type;
    USHORT Size;
    IO_STATUS_BLOCK IoStatus;
    PFILE_OBJECT FileObject;
    LARGE_INTEGER AllocationSize;
    ULONG CreateOptions;
    USHORT FileAttributes;
    USHORT ShareAccess;
    ULONG Options;
    ULONG Disposition;
    ULONG DesiredAccess;
    ULONG Reserved2C;
} OPEN_PACKET;

NTSTATUS IoCreateFile(HANDLE* FileHandle, ULONG DesiredAccess, POBJECT_ATTRIBUTES ObjectAttributes,
                      PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER AllocationSize, ULONG FileAttributes,
                      ULONG ShareAccess, ULONG Disposition, ULONG CreateOptions, ULONG Options) {
    OPEN_PACKET Packet;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Packet.Type = IO_TYPE_OPEN_PACKET;
    Packet.Size = sizeof(OPEN_PACKET);
    if (AllocationSize) {
        Packet.AllocationSize = *AllocationSize;
    } else {
        Packet.AllocationSize.QuadPart = 0;
    }
    Packet.FileAttributes = (USHORT)FileAttributes;
    Packet.ShareAccess = (USHORT)ShareAccess;
    Packet.Disposition = Disposition;
    Packet.FileObject = NULL;
    Packet.DesiredAccess = DesiredAccess;
    Packet.IoStatus.Status = STATUS_SUCCESS;
    Packet.CreateOptions = CreateOptions;
    Packet.Options = Options;
    Status = ObOpenObjectByName(ObjectAttributes, &IoFileObjectType, &Packet, FileHandle);
    IoStatusBlock->Information = Packet.IoStatus.Information;
    IoStatusBlock->Status = Packet.IoStatus.Status;
    return Status;
}

void IoDeleteDevice(PDEVICE_OBJECT DeviceObject) {
    KIRQL OldIrql;

    if (DeviceObject->Flags & DO_DEVICE_HAS_NAME) {
        ObMakeTemporaryObject(DeviceObject);
    }
    OldIrql = IoAcquireDeviceObjectLock();
    DeviceObject->DeletePending = TRUE;
    if (!DeviceObject->ReferenceCount) {
        IopCompleteDelete(DeviceObject, OldIrql);
    } else {
        IoReleaseDeviceObjectLock(OldIrql);
    }
}

NTSTATUS IoDismountVolume(PDEVICE_OBJECT DeviceObject) {
    NTSTATUS Status;
    KIRQL OldIrql;
    PDEVICE_OBJECT Mounted;

    OldIrql = IoAcquireDeviceObjectLock();
    Mounted = DeviceObject->MountedDevice;
    if (Mounted) {
        if (Mounted->DriverObject->DriverDismountVolume) {
            ++Mounted->ReferenceCount;
            Status = STATUS_SUCCESS;
        } else {
            Status = STATUS_INVALID_DEVICE_REQUEST;
            Mounted = NULL;
        }
    } else {
        Status = STATUS_VOLUME_DISMOUNTED;
    }
    IoReleaseDeviceObjectLock(OldIrql);
    if (Mounted) {
        Status = Mounted->DriverObject->DriverDismountVolume(Mounted);
        IopDecrementDeviceObjectRef(Mounted);
    }
    return Status;
}

NTSTATUS IoDismountVolumeByFileHandle(HANDLE FileHandle) {
    PVOID Object;
    FILE_OBJECT* FileObject;
    NTSTATUS Status;

    KeEnterCriticalRegion();
    Status = ObReferenceObjectByHandle(FileHandle, &IoFileObjectType, &Object);
    FileObject = Object;
    if (NT_SUCCESS(Status)) {
        Status = IoDismountVolume(FileObject->DeviceObject);
        ObDereferenceObject(FileObject);
    }
    KeLeaveCriticalRegion();
    return Status;
}

NTSTATUS IoDismountVolumeByName(PANSI_STRING DeviceName) {
    PVOID Object;
    PDEVICE_OBJECT DeviceObject;
    NTSTATUS Status;

    KeEnterCriticalRegion();
    Status = ObReferenceObjectByName(DeviceName, 0, &IoDeviceObjectType, NULL, &Object);
    DeviceObject = Object;
    if (NT_SUCCESS(Status)) {
        Status = IoDismountVolume(DeviceObject);
        ObDereferenceObject(DeviceObject);
    }
    KeLeaveCriticalRegion();
    return Status;
}

void IoFreeIrp(PIRP Irp) {
    ASSERT(((volatile IRP*)Irp)->Type == IO_TYPE_IRP);
    if (Irp->Type != IO_TYPE_IRP) {
        KeBugCheckEx(MULTIPLE_IRP_COMPLETE_REQUESTS, (ULONG_PTR)Irp, 0x624, 0, 0);
    }
    ASSERT(Irp->ThreadListEntry.Flink == &Irp->ThreadListEntry);
    Irp->Type = 0;
    ASSERT(Irp->CurrentLocation >= Irp->StackCount);
    ExFreePool(Irp);
}

static __forceinline void IopInitializeIrp(PIRP Irp, USHORT PacketSize, CHAR StackSize) {
    memset(Irp, 0, PacketSize);
    Irp->Type = IO_TYPE_IRP;
    Irp->Size = PacketSize;
    Irp->StackCount = StackSize;
    Irp->CurrentLocation = StackSize + 1;
    InitializeListHead(&Irp->ThreadListEntry);
    Irp->CurrentStackLocation = (PIO_STACK_LOCATION)(Irp + 1) + StackSize;
}

void IoInitializeIrp(PIRP Irp, USHORT PacketSize, CHAR StackSize) {
    IopInitializeIrp(Irp, PacketSize, StackSize);
}

NTSTATUS IoInvalidDeviceRequest(PDEVICE_OBJECT DeviceObject, PIRP Irp) {
    Irp->IoStatus.Status = STATUS_INVALID_DEVICE_REQUEST;
    IoCompleteRequest(Irp, 0);
    return STATUS_INVALID_DEVICE_REQUEST;
}

NTSTATUS IoLockUserBuffer(PIRP Irp, ULONG Length) {
    ASSERT(Length != 0);
    if (!(Irp->Flags & (IRP_BUFFER_LOCKED | IRP_SEGMENT_ARRAY))) {
        ASSERT(((volatile IRP*)Irp)->UserBuffer != NULL);
        MmLockUnlockBufferPages(Irp->UserBuffer, Length, FALSE);
        Irp->Flags |= IRP_BUFFER_LOCKED;
        Irp->LockedBufferLength = Length;
    } else {
        ASSERT(Irp->LockedBufferLength == Length);
    }
    return STATUS_SUCCESS;
}

void IoQueueThreadIrp(PIRP Irp) {
    KIRQL OldIrql = KfRaiseIrql(APC_LEVEL);
    PLIST_ENTRY Head = &Irp->Thread->IrpList;
    PLIST_ENTRY First = Head->Flink;
    Irp->ThreadListEntry.Blink = Head;
    Irp->ThreadListEntry.Flink = First;
    First->Blink = &Irp->ThreadListEntry;
    Head->Flink = &Irp->ThreadListEntry;
    KfLowerIrql(OldIrql);
}

// A recursive StartIo request records its key and leaves the outer call to drain the queue.
void IopStartNextPacketDeferred(PDEVICE_OBJECT DeviceObject, ULONG Key, UCHAR Flags) {
    PKDEVICE_QUEUE_ENTRY Entry;
    PIRP Irp;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    do {
        if (_InterlockedIncrement(&DeviceObject->StartIoCount) > 1) {
            DeviceObject->StartIoKey = Key;
            DeviceObject->StartIoFlags = Flags;
        } else {
            DeviceObject->StartIoFlags = 0;
            DeviceObject->CurrentIrp = NULL;
            if (Flags & START_IO_BY_KEY) {
                Entry = KeRemoveByKeyDeviceQueue(&DeviceObject->DeviceQueue, Key);
            } else {
                Entry = KeRemoveDeviceQueue(&DeviceObject->DeviceQueue);
            }
            if (Entry) {
                Irp = CONTAINING_RECORD(Entry, IRP, DeviceQueueEntry);
                DeviceObject->CurrentIrp = Irp;
                DeviceObject->DriverObject->DriverStartIo(DeviceObject, Irp);
            }
        }
        if (_InterlockedDecrement(&DeviceObject->StartIoCount) != 0) {
            break;
        }
        Flags = DeviceObject->StartIoFlags;
        Key = DeviceObject->StartIoKey;
    } while (Flags & START_IO_PENDING);
}

void IoStartNextPacket(PDEVICE_OBJECT DeviceObject) {
    IopStartNextPacketDeferred(DeviceObject, 0, START_IO_PENDING);
}

void IoStartNextPacketByKey(PDEVICE_OBJECT DeviceObject, ULONG Key) {
    IopStartNextPacketDeferred(DeviceObject, Key, START_IO_PENDING | START_IO_BY_KEY);
}

void IoStartPacket(PDEVICE_OBJECT DeviceObject, PIRP Irp, PULONG Key) {
    bool Queued;
    KIRQL OldIrql = KeRaiseIrqlToDpcLevel();
    if (Key) {
        Queued = KeInsertByKeyDeviceQueue(&DeviceObject->DeviceQueue, &Irp->DeviceQueueEntry, *Key);
    } else {
        Queued = KeInsertDeviceQueue(&DeviceObject->DeviceQueue, &Irp->DeviceQueueEntry);
    }
    if (!Queued) {
        DeviceObject->CurrentIrp = Irp;
        DeviceObject->DriverObject->DriverStartIo(DeviceObject, Irp);
    }
    KfLowerIrql(OldIrql);
}

PIRP IoAllocateIrp(CHAR StackSize) {
    USHORT Size = (USHORT)(sizeof(IRP) + StackSize * sizeof(IO_STACK_LOCATION));
    PIRP Irp = ExAllocatePoolWithTag(Size, ' prI');
    if (Irp) {
        IopInitializeIrp(Irp, Size, StackSize);
    }
    return Irp;
}

PIRP IoBuildAsynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                   ULONG Length, PLARGE_INTEGER StartingOffset, PIO_STATUS_BLOCK IoStatusBlock) {
    PIRP Irp = IoAllocateIrp(DeviceObject->StackSize);
    PIO_STACK_LOCATION Stack;

    if (!Irp) {
        return NULL;
    }
    Irp->Thread = GetKPCR->CurrentThread;
    Stack = Irp->CurrentStackLocation - 1;
    Stack->MajorFunction = (UCHAR)MajorFunction;
    if (MajorFunction != IRP_MJ_FLUSH_BUFFERS) {
        Irp->UserBuffer = Buffer;
        if ((DeviceObject->Flags & DO_DIRECT_IO) && Length) {
            IoLockUserBuffer(Irp, Length);
        }
        if (MajorFunction == IRP_MJ_READ) {
            Stack->Parameters.Read.Length = Length;
            Stack->Parameters.Read.ByteOffset = *StartingOffset;
        } else {
            Stack->Parameters.Write.Length = Length;
            Stack->Parameters.Write.ByteOffset = *StartingOffset;
        }
    }
    Irp->UserIosb = IoStatusBlock;
    return Irp;
}

PIRP IoBuildDeviceIoControlRequest(ULONG IoControlCode, PDEVICE_OBJECT DeviceObject, PVOID InputBuffer,
                                   ULONG InputLength, PVOID OutputBuffer, ULONG OutputLength,
                                   PKEVENT Event, PIO_STATUS_BLOCK IoStatusBlock) {
    PIRP Irp = IoAllocateIrp(DeviceObject->StackSize);
    PIO_STACK_LOCATION Stack;

    if (!Irp) {
        return NULL;
    }
    Stack = Irp->CurrentStackLocation - 1;
    Irp->UserBuffer = OutputBuffer;
    Stack->MajorFunction = IRP_MJ_DEVICE_CONTROL;
    Stack->Parameters.DeviceIoControl.OutputBufferLength = OutputLength;
    Stack->Parameters.DeviceIoControl.InputBufferLength = InputLength;
    Stack->Parameters.DeviceIoControl.IoControlCode = IoControlCode;
    Stack->Parameters.DeviceIoControl.InputBuffer = InputBuffer;
    if (OutputLength && ((IoControlCode & 3) == 1 || (IoControlCode & 3) == 2)) {
        IoLockUserBuffer(Irp, OutputLength);
    }
    Irp->UserIosb = IoStatusBlock;
    Irp->UserEvent = Event;
    Irp->Thread = GetKPCR->CurrentThread;
    IoQueueThreadIrp(Irp);
    return Irp;
}

PIRP IoBuildSynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                  ULONG Length, PLARGE_INTEGER StartingOffset, PKEVENT Event,
                                  PIO_STATUS_BLOCK IoStatusBlock) {
    PIRP Irp = IoBuildAsynchronousFsdRequest(MajorFunction, DeviceObject, Buffer, Length, StartingOffset,
                                              IoStatusBlock);
    if (!Irp) {
        return NULL;
    }
    Irp->UserEvent = Event;
    IoQueueThreadIrp(Irp);
    return Irp;
}

static __forceinline void IopInitializeEvent(PKEVENT Event) {
    Event->Header.Type = NotificationEvent;
    Event->Header.SignalState = 0;
    InitializeListHead(&Event->Header.WaitListHead);
}

NTSTATUS IoSynchronousDeviceIoControlRequest(ULONG IoControlCode, PDEVICE_OBJECT DeviceObject,
                                             PVOID InputBuffer, ULONG InputLength, PVOID OutputBuffer,
                                             ULONG OutputLength, PULONG_PTR Information) {
    KEVENT Event;
    IO_STATUS_BLOCK IoStatus;
    PIRP Irp;
    NTSTATUS Status;

    IopInitializeEvent(&Event);
    Irp = IoBuildDeviceIoControlRequest(IoControlCode, DeviceObject, InputBuffer, InputLength, OutputBuffer,
                                        OutputLength, &Event, &IoStatus);
    if (Irp) {
        Status = IoCallDriver(DeviceObject, Irp);
        if (Status == STATUS_PENDING) {
            KeWaitForSingleObject(&Event, 0, 0, FALSE, NULL);
            Status = IoStatus.Status;
        }
    } else {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    // The original copies Information even when IRP allocation fails.
    if (Information) {
        *Information = IoStatus.Information;
    }
    return Status;
}

NTSTATUS IoSynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                 ULONG Length, PLARGE_INTEGER StartingOffset) {
    KEVENT Event;
    IO_STATUS_BLOCK IoStatus;
    PIRP Irp;
    NTSTATUS Status;

    IopInitializeEvent(&Event);
    Irp = IoBuildAsynchronousFsdRequest(MajorFunction, DeviceObject, Buffer, Length, StartingOffset, &IoStatus);
    if (Irp) {
        Irp->UserEvent = &Event;
        IoQueueThreadIrp(Irp);
        Status = IoCallDriver(DeviceObject, Irp);
        if (Status == STATUS_PENDING) {
            KeWaitForSingleObject(&Event, 0, 0, FALSE, NULL);
            Status = IoStatus.Status;
        }
    } else {
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    return Status;
}
