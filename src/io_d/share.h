#pragma once

#include <io_d/irp.h>

typedef struct _SHARE_ACCESS {
    UCHAR OpenCount;
    UCHAR Readers;
    UCHAR Writers;
    UCHAR Deleters;
    UCHAR SharedRead;
    UCHAR SharedWrite;
    UCHAR SharedDelete;
} SHARE_ACCESS, *PSHARE_ACCESS;

NTSTATUS IoCheckShareAccess(ULONG DesiredAccess, ULONG DesiredShareAccess, FILE_OBJECT* FileObject,
                            PSHARE_ACCESS ShareAccess, bool Update);
void IoRemoveShareAccess(FILE_OBJECT* FileObject, PSHARE_ACCESS ShareAccess);
void IoSetShareAccess(ULONG DesiredAccess, ULONG DesiredShareAccess, FILE_OBJECT* FileObject,
                      PSHARE_ACCESS ShareAccess);
