#pragma once

#include <io_d/complete.h>
#include <io_d/iosubs.h>
#include <ke_d/devquobj.h>
#include <ke_d/eventobj.h>

typedef struct _IRP IRP, *PIRP;
typedef struct _DEVICE_OBJECT DEVICE_OBJECT, *PDEVICE_OBJECT;
typedef struct _FILE_OBJECT FILE_OBJECT, *PFILE_OBJECT;
typedef NTSTATUS (*PDRIVER_DISPATCH)(PDEVICE_OBJECT DeviceObject, PIRP Irp);
typedef NTSTATUS (*PIO_COMPLETION_ROUTINE)(PDEVICE_OBJECT DeviceObject, PIRP Irp, PVOID Context);

typedef void (*PIOP_CANCEL_ROUTINE)(PDEVICE_OBJECT DeviceObject, PIRP Irp);

typedef struct _IOP_COMPLETION_CONTEXT {
    PKQUEUE Port;
    PVOID Key;
} IOP_COMPLETION_CONTEXT;

// Partial file object shared by the access and request paths.
struct _FILE_OBJECT {
    UCHAR Reserved00[2];
    UCHAR Flags;
    UCHAR Access;
    PDEVICE_OBJECT DeviceObject;
    UCHAR Reserved08[8];
    NTSTATUS FinalStatus;
    UCHAR Reserved14[0xC];
    IOP_COMPLETION_CONTEXT* CompletionContext;
    LONG LockCount;
    KEVENT Lock;
    KEVENT Event;
};

typedef struct _DRIVER_OBJECT {
    void (*DriverStartIo)(PDEVICE_OBJECT DeviceObject, PIRP Irp);
    void (*DriverDeleteDevice)(PDEVICE_OBJECT DeviceObject);
    NTSTATUS (*DriverDismountVolume)(PDEVICE_OBJECT DeviceObject);
    PDRIVER_DISPATCH MajorFunction[];
} DRIVER_OBJECT, *PDRIVER_OBJECT;

struct _DEVICE_OBJECT {
    USHORT Type;
    USHORT Size;
    LONG ReferenceCount;
    PDRIVER_OBJECT DriverObject;
    PDEVICE_OBJECT MountedDevice;
    PIRP CurrentIrp;
    ULONG Flags;
    PVOID DeviceExtension;
    UCHAR DeviceType;
    UCHAR StartIoFlags;
    CHAR StackSize;
    BOOLEAN DeletePending;
    ULONG Reserved20;
    ULONG AlignmentRequirement;
    KDEVICE_QUEUE DeviceQueue;
    KEVENT DeviceLock;
    volatile LONG StartIoCount;
    ULONG StartIoKey;
};

// Stack locations have four-byte alignment, including the 64-bit read/write offset.
#pragma pack(push, 4)
typedef struct _IO_STACK_LOCATION {
    UCHAR MajorFunction;
    UCHAR MinorFunction;
    UCHAR Flags;
    UCHAR Control;
    union {
        struct {
            ULONG Length;
            ULONG Reserved;
            LARGE_INTEGER ByteOffset;
        } Read, Write;
        struct {
            ULONG OutputBufferLength;
            PVOID InputBuffer;
            ULONG InputBufferLength;
            ULONG IoControlCode;
        } DeviceIoControl;
        ULONG Arguments[4];
    } Parameters;
    PDEVICE_OBJECT DeviceObject;
    PFILE_OBJECT FileObject;
    PIO_COMPLETION_ROUTINE CompletionRoutine;
    PVOID Context;
} IO_STACK_LOCATION, *PIO_STACK_LOCATION;
#pragma pack(pop)

enum { IopCompletionPacketIrp, IopCompletionPacketMini };

// The packet type follows the list entry in both IRPs and mini packets.
typedef struct _IOP_COMPLETION_PACKET {
    LIST_ENTRY ListEntry;
    ULONG PacketType;
} IOP_COMPLETION_PACKET;

struct _IRP {
    USHORT Type;
    USHORT Size;
    ULONG Flags;
    LIST_ENTRY ThreadListEntry;
    IO_STATUS_BLOCK IoStatus;
    CHAR StackCount;
    CHAR CurrentLocation;
    BOOLEAN PendingReturned;
    BOOLEAN Cancel;
    PVOID UserBuffer;
    PIO_STATUS_BLOCK UserIosb;
    PKEVENT UserEvent;
    PKNORMAL_ROUTINE UserApcRoutine;
    PVOID ApcContext;
    // Dispatch, APC delivery and completion queueing reuse the same tail space.
    union {
        struct {
            union {
                KDEVICE_QUEUE_ENTRY DeviceQueueEntry;
                PVOID DriverContext[4];
                PVOID CompletionKey;
            };
            ULONG LockedBufferLength;
            PKTHREAD Thread;
            union {
                struct {
                    LIST_ENTRY ListEntry;
                    PIO_STACK_LOCATION CurrentStackLocation;
                };
                IOP_COMPLETION_PACKET CompletionPacket;
            };
            PFILE_OBJECT OriginalFileObject;
        };
        KAPC Apc;
    };
    PIOP_CANCEL_ROUTINE CancelRoutine;
    ULONG Reserved5C;
};

extern const OBJECT_TYPE IoDeviceObjectType;
extern const OBJECT_TYPE IoFileObjectType;

void IoAcquireCancelSpinLock(void);
KIRQL IoAcquireDeviceObjectLock(void);
void IoReleaseDeviceObjectLock(KIRQL OldIrql);
NTSTATUS IoCallDriver(PDEVICE_OBJECT DeviceObject, PIRP Irp);
void IoCancelThreadIo(PKTHREAD Thread);
NTSTATUS IoCreateDevice(PDRIVER_OBJECT DriverObject, ULONG DeviceExtensionSize, PANSI_STRING DeviceName,
                        ULONG DeviceType, ULONG Attributes, PDEVICE_OBJECT* DeviceObject);
NTSTATUS IoCreateFile(HANDLE* FileHandle, ULONG DesiredAccess, POBJECT_ATTRIBUTES ObjectAttributes,
                      PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER AllocationSize, ULONG FileAttributes,
                      ULONG ShareAccess, ULONG Disposition, ULONG CreateOptions, ULONG Options);
void IoDeleteDevice(PDEVICE_OBJECT DeviceObject);
NTSTATUS IoDismountVolume(PDEVICE_OBJECT DeviceObject);
NTSTATUS IoDismountVolumeByFileHandle(HANDLE FileHandle);
NTSTATUS IoDismountVolumeByName(PANSI_STRING DeviceName);
void IoFreeIrp(PIRP Irp);
void IoInitializeIrp(PIRP Irp, USHORT PacketSize, CHAR StackSize);
NTSTATUS IoInvalidDeviceRequest(PDEVICE_OBJECT DeviceObject, PIRP Irp);
NTSTATUS IoLockUserBuffer(PIRP Irp, ULONG Length);
void IoQueueThreadIrp(PIRP Irp);
void IopStartNextPacketDeferred(PDEVICE_OBJECT DeviceObject, ULONG Key, UCHAR Flags);
void IoStartNextPacket(PDEVICE_OBJECT DeviceObject);
void IoStartNextPacketByKey(PDEVICE_OBJECT DeviceObject, ULONG Key);
void IoStartPacket(PDEVICE_OBJECT DeviceObject, PIRP Irp, PULONG Key);
PIRP IoAllocateIrp(CHAR StackSize);
PIRP IoBuildAsynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                   ULONG Length, PLARGE_INTEGER StartingOffset, PIO_STATUS_BLOCK IoStatusBlock);
PIRP IoBuildDeviceIoControlRequest(ULONG IoControlCode, PDEVICE_OBJECT DeviceObject, PVOID InputBuffer,
                                   ULONG InputLength, PVOID OutputBuffer, ULONG OutputLength,
                                   PKEVENT Event, PIO_STATUS_BLOCK IoStatusBlock);
PIRP IoBuildSynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                  ULONG Length, PLARGE_INTEGER StartingOffset, PKEVENT Event,
                                  PIO_STATUS_BLOCK IoStatusBlock);
NTSTATUS IoSynchronousDeviceIoControlRequest(ULONG IoControlCode, PDEVICE_OBJECT DeviceObject,
                                             PVOID InputBuffer, ULONG InputLength, PVOID OutputBuffer,
                                             ULONG OutputLength, PULONG_PTR Information);
NTSTATUS IoSynchronousFsdRequest(ULONG MajorFunction, PDEVICE_OBJECT DeviceObject, PVOID Buffer,
                                 ULONG Length, PLARGE_INTEGER StartingOffset);
