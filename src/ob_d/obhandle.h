#pragma once

#include <ob_d/ob.h>

void ObpDetachNamedObject(PVOID Object, KIRQL OldIrql);
void ObpDecrementObjectHandleCount(PVOID Object, KIRQL OldIrql);
NTSTATUS NtClose(HANDLE Handle);
void ObpCloseAllTitleHandles(void);
NTSTATUS NtDuplicateObject(HANDLE SourceHandle, HANDLE* TargetHandle, ULONG Options);
void ObMakeTemporaryObject(PVOID Object);
NTSTATUS NtMakeTemporaryObject(HANDLE Handle);
