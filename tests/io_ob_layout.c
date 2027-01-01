// Offsets used by the 21256.18_D PowerPC code. Compile with the target compiler.
#include "layout.h"

#include <io_d/complete.h>
#include <io_d/fsapi.h>
#include <io_d/fsrtl.h>
#include <io_d/internal.h>
#include <io_d/iosubs.h>
#include <io_d/irp.h>
#include <io_d/share.h>
#include <ob_d/ob.h>
#include <ob_d/obdir.h>
#include <ob_d/obhandle.h>
#include <ob_d/oblink.h>
#include <ob_d/obmanage.h>
#include <ob_d/obref.h>
#include <ob_d/obtable.h>
#include <ob_d/obthread.h>

WIDTH(DEVICE_OBJECT, 0x50);
OFFSET(DEVICE_OBJECT, DeviceQueue, 0x28);
OFFSET(DEVICE_OBJECT, DeviceLock, 0x38);

OFFSET(FILE_OBJECT, DeviceObject, 0x4);
OFFSET(FILE_OBJECT, FinalStatus, 0x10);
OFFSET(FILE_OBJECT, CompletionContext, 0x20);
OFFSET(FILE_OBJECT, LockCount, 0x24);
OFFSET(FILE_OBJECT, Lock, 0x28);
OFFSET(FILE_OBJECT, Event, 0x38);

WIDTH(IO_STACK_LOCATION, 0x24);
OFFSET(IO_STACK_LOCATION, DeviceObject, 0x14);
OFFSET(IO_STACK_LOCATION, CompletionRoutine, 0x1c);

WIDTH(IO_STATUS_BLOCK, 0x8);

WIDTH(IRP, 0x60);
OFFSET(IRP, ThreadListEntry, 0x8);
OFFSET(IRP, IoStatus, 0x10);
OFFSET(IRP, PendingReturned, 0x1a);
OFFSET(IRP, UserIosb, 0x20);
OFFSET(IRP, UserApcRoutine, 0x28);
OFFSET(IRP, ApcContext, 0x2c);
OFFSET(IRP, Apc, 0x30);
OFFSET(IRP, CompletionKey, 0x30);
OFFSET(IRP, Thread, 0x44);
OFFSET(IRP, CompletionPacket, 0x48);
OFFSET(IRP, CurrentStackLocation, 0x50);
OFFSET(IRP, OriginalFileObject, 0x54);
OFFSET(IRP, CancelRoutine, 0x58);

WIDTH(OBJECT_ATTRIBUTES, 0xc);

WIDTH(OBJECT_DIRECTORY, 0x34);

WIDTH(OBJECT_DIRECTORY_INFORMATION, 0xc);

OFFSET(OBJECT_HANDLE_TABLE, Lock, 0x30);
OFFSET(OBJECT_HANDLE_TABLE, HandlePrefix, 0x35);

WIDTH(OBJECT_HEADER, 0x10);
OFFSET(OBJECT_HEADER, NameHashIndex, 0xe);

WIDTH(OBJECT_HEADER_NAME_INFO, 0x10);

WIDTH(OBJECT_SYMBOLIC_LINK, 0xc);

WIDTH(OBJECT_TYPE, 0x1c);

WIDTH(SHARE_ACCESS, 0x7);
