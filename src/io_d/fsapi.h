#pragma once

#include <io_d/irp.h>

void IopFsServiceCleanup5(PFILE_OBJECT File, bool Locked, PKEVENT Event, PIRP Irp);
void IopFsServiceCleanup3(PFILE_OBJECT File, bool Locked);
NTSTATUS IopSynchronousServiceTail(PDEVICE_OBJECT Device, PIRP Irp, PFILE_OBJECT File,
                                   bool Deferred, bool Synchronous);
NTSTATUS IopSynchronousApiServiceTail(NTSTATUS Status, PKEVENT Event, PVOID Reserved,
                                      PIO_STATUS_BLOCK LocalStatus, PIO_STATUS_BLOCK IoStatus);
NTSTATUS NtCreateFile(HANDLE* FileHandle, ULONG Access, POBJECT_ATTRIBUTES Attributes,
                      PIO_STATUS_BLOCK IoStatus, PLARGE_INTEGER AllocationSize, ULONG FileAttributes,
                      ULONG ShareAccess, ULONG Disposition, ULONG CreateOptions);
NTSTATUS NtOpenFile(HANDLE* FileHandle, ULONG Access, POBJECT_ATTRIBUTES Attributes, PIO_STATUS_BLOCK IoStatus,
                    ULONG ShareAccess, ULONG OpenOptions);
NTSTATUS NtReadFile(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                    PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset);
NTSTATUS NtWriteFile(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                     PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset);
NTSTATUS NtReadFileScatter(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                           PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset);
NTSTATUS NtWriteFileGather(HANDLE File, HANDLE Event, PKNORMAL_ROUTINE Apc, PVOID Context,
                           PIO_STATUS_BLOCK IoStatus, PVOID Buffer, ULONG Length, PLARGE_INTEGER Offset);
bool IopCancelIoRequests(PFILE_OBJECT File, PIO_STATUS_BLOCK IoStatus);
NTSTATUS NtCancelIoFileEx(HANDLE FileHandle, PIO_STATUS_BLOCK IoStatus);
NTSTATUS NtQueryFullAttributesFile(POBJECT_ATTRIBUTES Attributes, PVOID Information);
