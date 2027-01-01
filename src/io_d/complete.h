#pragma once

#include <ob_d/ob.h>
#include <ke_d/queueobj.h>

typedef struct _IO_STATUS_BLOCK {
    NTSTATUS Status;
    ULONG_PTR Information;
} IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;

typedef struct _IO_COMPLETION_BASIC_INFORMATION {
    LONG Depth;
} IO_COMPLETION_BASIC_INFORMATION, *PIO_COMPLETION_BASIC_INFORMATION;

extern const OBJECT_TYPE IoCompletionObjectType;

NTSTATUS NtCreateIoCompletion(HANDLE* IoCompletionHandle, ULONG DesiredAccess,
                              POBJECT_ATTRIBUTES ObjectAttributes, ULONG Count);
NTSTATUS NtQueryIoCompletion(HANDLE IoCompletionHandle,
                             PIO_COMPLETION_BASIC_INFORMATION IoCompletionInformation);
NTSTATUS NtRemoveIoCompletion(HANDLE IoCompletionHandle, PVOID* KeyContext, PVOID* ApcContext,
                              PIO_STATUS_BLOCK IoStatusBlock, PLARGE_INTEGER Timeout);
NTSTATUS IoSetIoCompletion(PKQUEUE IoCompletion, PVOID KeyContext, PVOID ApcContext, NTSTATUS IoStatus,
                           ULONG_PTR IoStatusInformation);
void IopDeleteIoCompletion(PVOID Object);
NTSTATUS NtSetIoCompletion(HANDLE IoCompletionHandle, PVOID KeyContext, PVOID ApcContext, NTSTATUS IoStatus,
                           ULONG_PTR IoStatusInformation);
