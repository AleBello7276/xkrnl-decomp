#pragma once

#include <io_d/irp.h>

void IopAcquireFileObjectLock(FILE_OBJECT* FileObject);
void IopReleaseFileObjectLock(FILE_OBJECT* FileObject);
void IopUserRundown(PKAPC Apc);
void IopCompleteDelete(DEVICE_OBJECT* DeviceObject, KIRQL OldIrql);
void IopDecrementDeviceObjectRef(DEVICE_OBJECT* DeviceObject);
void IopCancelIrp(IRP* Irp);
void IopCompleteRequest(PKAPC Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* NormalContext,
                        PVOID* SystemArgument1, PVOID* SystemArgument2);
