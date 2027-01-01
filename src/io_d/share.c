#include "share.h"

#define FILE_READ_DATA 0x0001
#define FILE_WRITE_DATA 0x0002
#define FILE_APPEND_DATA 0x0004
#define FILE_EXECUTE 0x0020
#define DELETE 0x10000

#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define FILE_SHARE_DELETE 4

#define FO_READ_ACCESS 0x40
#define FO_WRITE_ACCESS 0x20
#define FO_DELETE_ACCESS 0x10
#define FO_SHARED_READ 0x08
#define FO_SHARED_WRITE 0x04
#define FO_SHARED_DELETE 0x02
#define FO_ACCESS_MASK (FO_READ_ACCESS | FO_WRITE_ACCESS | FO_DELETE_ACCESS)
#define FO_SHARE_MASK (FO_SHARED_READ | FO_SHARED_WRITE | FO_SHARED_DELETE)

#define IopSetFileAccess(FileObject, DesiredAccess, DesiredShareAccess, Result)                          \
    do {                                                                                                 \
        Result = 0;                                                                                      \
        Result |= (DesiredAccess & (FILE_READ_DATA | FILE_EXECUTE)) ? FO_READ_ACCESS : 0;                \
        Result |= (DesiredAccess & (FILE_WRITE_DATA | FILE_APPEND_DATA)) ? FO_WRITE_ACCESS : 0;          \
        Result |= (DesiredAccess & DELETE) ? FO_DELETE_ACCESS : 0;                                       \
        Result |= (DesiredShareAccess & FILE_SHARE_READ) ? FO_SHARED_READ : 0;                           \
        Result |= (DesiredShareAccess & FILE_SHARE_WRITE) ? FO_SHARED_WRITE : 0;                         \
        Result |= (DesiredShareAccess & FILE_SHARE_DELETE) ? FO_SHARED_DELETE : 0;                       \
        Result |= FileObject->Access & ~(FO_ACCESS_MASK | FO_SHARE_MASK);                                \
        FileObject->Access = (UCHAR)Result;                                                              \
    } while (0)

NTSTATUS IoCheckShareAccess(ULONG DesiredAccess, ULONG DesiredShareAccess, FILE_OBJECT* FileObject,
                            PSHARE_ACCESS ShareAccess, bool Update) {
    ULONG Access;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    IopSetFileAccess(FileObject, DesiredAccess, DesiredShareAccess, Access);

    // Metadata-only opens do not participate in the share counts.
    if (Access & FO_ACCESS_MASK) {
        if (ShareAccess->OpenCount == 0xFF ||
            ((Access & FO_READ_ACCESS) && ShareAccess->SharedRead < ShareAccess->OpenCount) ||
            ((Access & FO_WRITE_ACCESS) && ShareAccess->SharedWrite < ShareAccess->OpenCount) ||
            ((Access & FO_DELETE_ACCESS) && ShareAccess->SharedDelete < ShareAccess->OpenCount) ||
            (ShareAccess->Readers && !(Access & FO_SHARED_READ)) ||
            (ShareAccess->Writers && !(Access & FO_SHARED_WRITE)) ||
            (ShareAccess->Deleters && !(Access & FO_SHARED_DELETE))) {
            return STATUS_SHARING_VIOLATION;
        }

        if (Update) {
            ShareAccess->OpenCount++;
            ShareAccess->Readers += (Access & FO_READ_ACCESS) != 0;
            ShareAccess->Writers += (Access & FO_WRITE_ACCESS) != 0;
            ShareAccess->Deleters += (Access & FO_DELETE_ACCESS) != 0;
            ShareAccess->SharedRead += (Access & FO_SHARED_READ) != 0;
            ShareAccess->SharedWrite += (Access & FO_SHARED_WRITE) != 0;
            ShareAccess->SharedDelete += (Access & FO_SHARED_DELETE) != 0;
        }
    }
    return STATUS_SUCCESS;
}

void IoRemoveShareAccess(FILE_OBJECT* FileObject, PSHARE_ACCESS ShareAccess) {
    ULONG Access;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Access = FileObject->Access;
    if (Access & FO_ACCESS_MASK) {
        ShareAccess->OpenCount--;
        if (Access & FO_READ_ACCESS) {
            ShareAccess->Readers--;
        }
        if (Access & FO_WRITE_ACCESS) {
            ShareAccess->Writers--;
        }
        if (Access & FO_DELETE_ACCESS) {
            ShareAccess->Deleters--;
        }
        if (Access & FO_SHARED_READ) {
            ShareAccess->SharedRead--;
        }
        if (Access & FO_SHARED_WRITE) {
            ShareAccess->SharedWrite--;
        }
        if (Access & FO_SHARED_DELETE) {
            ShareAccess->SharedDelete--;
        }
    }
}

void IoSetShareAccess(ULONG DesiredAccess, ULONG DesiredShareAccess, FILE_OBJECT* FileObject,
                      PSHARE_ACCESS ShareAccess) {
    ULONG Access;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    IopSetFileAccess(FileObject, DesiredAccess, DesiredShareAccess, Access);

    if (Access & FO_ACCESS_MASK) {
        ShareAccess->OpenCount = 1;
        ShareAccess->Readers = (Access & FO_READ_ACCESS) != 0;
        ShareAccess->Writers = (Access & FO_WRITE_ACCESS) != 0;
        ShareAccess->Deleters = (Access & FO_DELETE_ACCESS) != 0;
        ShareAccess->SharedRead = (Access & FO_SHARED_READ) != 0;
        ShareAccess->SharedWrite = (Access & FO_SHARED_WRITE) != 0;
        ShareAccess->SharedDelete = (Access & FO_SHARED_DELETE) != 0;
    } else {
        ShareAccess->OpenCount = 0;
        ShareAccess->Readers = 0;
        ShareAccess->Writers = 0;
        ShareAccess->Deleters = 0;
        ShareAccess->SharedRead = 0;
        ShareAccess->SharedWrite = 0;
        ShareAccess->SharedDelete = 0;
    }
}
