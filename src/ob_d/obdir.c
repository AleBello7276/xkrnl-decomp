#include "ob_d/obdir.h"

#include <ex_d/pool.h>
#include <io_d/irp.h>
#include <ke_d/miscc.h>
#include <ntosrtl/string.h>
#include <ob_d/oblink.h>
#include <ob_d/obmanage.h>
#include <ob_d/obref.h>

const OBJECT_TYPE ObDirectoryObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, NULL, NULL, &ObDefaultObject, 'eriD'
};

NTSTATUS NtCreateDirectoryObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes) {
    PVOID Object;
    NTSTATUS Status;

    Status = ObCreateObject(&ObDirectoryObjectType, ObjectAttributes, sizeof(OBJECT_DIRECTORY), &Object);
    if (NT_SUCCESS(Status)) {
        memset(Object, 0, sizeof(OBJECT_DIRECTORY));
        Status = ObInsertObject(Object, ObjectAttributes, 0, Handle);
    }
    return Status;
}

NTSTATUS NtOpenDirectoryObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes) {
    return ObOpenObjectByName(ObjectAttributes, &ObDirectoryObjectType, NULL, Handle);
}

NTSTATUS NtQueryDirectoryObject(HANDLE Handle, POBJECT_DIRECTORY_INFORMATION Buffer, ULONG Length,
                                BOOLEAN RestartScan, PULONG Context, PULONG ReturnLength) {
    POBJECT_DIRECTORY Directory;
    POBJECT_HEADER_NAME_INFO Entry;
    KIRQL OldIrql;
    NTSTATUS Status;
    ULONG RequiredLength;
    ULONG Index;
    ULONG Position;
    ULONG Bucket;
    ULONG CopyLength;

    if (Length < sizeof(*Buffer)) {
        return STATUS_INVALID_PARAMETER;
    }
    Status = ObReferenceObjectByHandle(Handle, &ObDirectoryObjectType, (PVOID*)&Directory);
    if (!NT_SUCCESS(Status)) {
        return Status;
    }

    Status = STATUS_NO_MORE_ENTRIES;
    RequiredLength = 0;
    // A directory cursor counts entries across all buckets, including truncated results.
    Index = RestartScan ? 0 : *Context;
    Position = 0;
    OldIrql = ObpAcquireGlobalLock();
    for (Bucket = 0; Bucket < OB_DIRECTORY_BUCKETS; Bucket++) {
        for (Entry = Directory->HashBuckets[Bucket]; Entry; Entry = Entry->ChainLink) {
            if (Position == Index) {
                CopyLength = Entry->Name.Length;
                RequiredLength = sizeof(*Buffer) + CopyLength;
                if (RequiredLength <= Length) {
                    Status = STATUS_SUCCESS;
                } else {
                    Status = STATUS_BUFFER_TOO_SMALL;
                    CopyLength = Length - sizeof(*Buffer);
                }
                Buffer->Type = NAME_INFO_TO_HEADER(Entry)->Type->PoolTag;
                Buffer->Name.Buffer = (PCHAR)(Buffer + 1);
                Buffer->Name.Length = Entry->Name.Length;
                Buffer->Name.MaximumLength = Entry->Name.Length;
                memcpy(Buffer->Name.Buffer, Entry->Name.Buffer, CopyLength);
                *Context = Index + 1;
                goto Done;
            }
            Position++;
        }
    }
Done:
    ObpReleaseGlobalLock(OldIrql);
    ObDereferenceObject(Directory);
    if (ReturnLength) {
        *ReturnLength = RequiredLength;
    }
    return Status;
}

ULONG ObpComputeHashIndex(PANSI_STRING Name) {
    const UCHAR* Buffer = (const UCHAR*)Name->Buffer;
    const UCHAR* End = Buffer + Name->Length;
    ULONG Hash = 0;

    while (Buffer < End) {
        ULONG Ch = *Buffer++;
        if (Ch < 0x80) {
            Hash = (Ch | 0x20) + (Hash >> 1) + Hash * 3;
        }
    }
    return Hash % OB_DIRECTORY_BUCKETS;
}

bool ObpLookupElementNameInDirectory(POBJECT_DIRECTORY Directory, PANSI_STRING Name, ULONG ResolveLink,
                                     PVOID* Object) {
    POBJECT_HEADER_NAME_INFO Entry;
    PVOID Found;

    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    Entry = Directory->HashBuckets[ObpComputeHashIndex(Name)];
    while (Entry) {
        if (RtlCompareString(&Entry->Name, Name, TRUE) == 0) {
            Found = NAME_INFO_TO_OBJECT(Entry);
            if (ResolveLink && OBJECT_TO_HEADER(Found)->Type == &ObSymbolicLinkObjectType) {
                Found = ((POBJECT_SYMBOLIC_LINK)Found)->LinkTargetObject;
            }
            *Object = Found;
            return TRUE;
        }
        Entry = Entry->ChainLink;
    }
    *Object = NULL;
    return FALSE;
}

NTSTATUS ObpReferenceObjectByName(HANDLE RootDirectory, PANSI_STRING ObjectName, ULONG Attributes,
                                  const OBJECT_TYPE* ObjectType, PVOID ParseContext, PVOID* Object) {
    POBJECT_HANDLE_TABLE Table;
    POBJECT_HEADER Header;
    PVOID Found;
    PVOID Parsed;
    ANSI_STRING RemainingName;
    ANSI_STRING Element;
    ULONG ResolveLink;
    NTSTATUS Status;
    KIRQL OldIrql;

    *Object = NULL;
    Table = ObpGetCurrentObjectHandleTable();
    OldIrql = ObpAcquireGlobalLock();
    if (ObjectName) {
        RemainingName = *ObjectName;
    } else {
        memset(&RemainingName, 0, sizeof(RemainingName));
    }
    ResolveLink = TRUE;
    if (RootDirectory) {
        if (RootDirectory == OB_WIN32_DEVICES_DIRECTORY) {
            Found = KeGetCurrentProcessType() == OB_TITLE_PROCESS ? ObpTitleWin32DevicesDirectoryObject
                                                                 : ObpSystemWin32DevicesDirectoryObject;
        } else if (RootDirectory == OB_WIN32_OBJECTS_DIRECTORY) {
            Found = KeGetCurrentProcessType() == OB_TITLE_PROCESS ? ObpTitleWin32ObjectsDirectoryObject
                                                                 : ObpSystemWin32ObjectsDirectoryObject;
        } else {
            Found = ObpGetObjectHandleObject(Table, RootDirectory, FALSE);
            if (!Found) {
                Status = STATUS_INVALID_HANDLE;
                goto Done;
            }
        }
        if (RemainingName.Length && RemainingName.Buffer[0] == '\\') {
            Status = STATUS_OBJECT_NAME_INVALID;
            goto Done;
        }
    } else {
        if (!RemainingName.Length || RemainingName.Buffer[0] != '\\') {
            Status = STATUS_OBJECT_NAME_INVALID;
            goto Done;
        }
        Found = ObpRootDirectoryObject;
        if (RemainingName.Length == 1) {
            RemainingName.Buffer++;
            RemainingName.Length = 0;
            RemainingName.MaximumLength = 0;
        } else {
            goto Lookup;
        }
    }

    for (;;) {
        Header = OBJECT_TO_HEADER(Found);
        if (!RemainingName.Length) {
            break;
        }
        if (Header->Type != &ObDirectoryObjectType) {
            if (!Header->Type->ParseProcedure) {
                Status = STATUS_OBJECT_PATH_NOT_FOUND;
                goto Done;
            }
            goto Parse;
        }
Lookup:
        ASSERT(OBJECT_TO_HEADER(Found)->Type == &ObDirectoryObjectType);
        ObDissectName(RemainingName, &Element, &RemainingName);
        if (RemainingName.Length) {
            if (RemainingName.Buffer[0] == '\\') {
                Status = STATUS_OBJECT_NAME_INVALID;
                goto Done;
            }
        } else if (ObjectType == &ObSymbolicLinkObjectType) {
            ResolveLink = FALSE;
        }
        if (!ObpLookupElementNameInDirectory(Found, &Element, ResolveLink, &Found)) {
            Status = RemainingName.Length ? STATUS_OBJECT_PATH_NOT_FOUND : STATUS_OBJECT_NAME_NOT_FOUND;
            goto Done;
        }
    }
    if (Header->Type->ParseProcedure) {
        goto Parse;
    }
    if (ObjectType && ObjectType != Header->Type) {
        Status = STATUS_OBJECT_TYPE_MISMATCH;
        goto Done;
    }
    ObReferenceObject(Found);
    *Object = Found;
    Status = STATUS_SUCCESS;
Done:
    ObpReleaseGlobalLock(OldIrql);
    return Status;

Parse:
    // Keep the parse object alive while calling its type-specific parser outside the lock.
    ObReferenceObject(Found);
    ObpReleaseGlobalLock(OldIrql);
    if (Header->Type != &IoFileObjectType && RemainingName.Buffer > ObjectName->Buffer) {
        RemainingName.Buffer--;
        RemainingName.Length++;
        RemainingName.MaximumLength = RemainingName.Length;
        ASSERT(RemainingName.Buffer[0] == '\\');
    }
    Parsed = NULL;
    Status = Header->Type->ParseProcedure(Found, ObjectType, Attributes, ObjectName, &RemainingName,
                                         ParseContext, &Parsed);
    ObDereferenceObject(Found);
    if (NT_SUCCESS(Status)) {
        ASSERT(Parsed != NULL);
        if (ObjectType && ObjectType != OBJECT_TO_HEADER(Parsed)->Type) {
            ObDereferenceObject(Parsed);
            Status = STATUS_OBJECT_TYPE_MISMATCH;
        } else {
            *Object = Parsed;
            Status = STATUS_SUCCESS;
        }
    }
    return Status;
}

void ObpDereferenceObjectHeaderNameInfoList(POBJECT_HEADER_NAME_INFO List) {
    while (List) {
        POBJECT_HEADER_NAME_INFO Next = List->ChainLink;
        POBJECT_DIRECTORY Directory = List->Directory;

        List->ChainLink = NULL;
        List->Directory = NULL;
        ObDereferenceObject(Directory);
        ObDereferenceObject(NAME_INFO_TO_OBJECT(List));
        List = Next;
    }
}

void ObpDetachNonDirectoryObjects(POBJECT_DIRECTORY Directory) {
    POBJECT_HEADER_NAME_INFO List;
    POBJECT_HEADER_NAME_INFO Entry;
    POBJECT_HEADER_NAME_INFO Next;
    POBJECT_HEADER_NAME_INFO Kept;
    ULONG Bucket;
    KIRQL OldIrql;

    OldIrql = ObpAcquireGlobalLock();
    List = NULL;
    for (Bucket = 0; Bucket < OB_DIRECTORY_BUCKETS; Bucket++) {
        Kept = NULL;
        Entry = Directory->HashBuckets[Bucket];
        while (Entry) {
            Next = Entry->ChainLink;
            if (NAME_INFO_TO_HEADER(Entry)->Type != &ObDirectoryObjectType) {
                Entry->ChainLink = List;
                List = Entry;
                NAME_INFO_TO_HEADER(Entry)->Flags &= ~OB_FLAG_ATTACHED;
            } else {
                Entry->ChainLink = Kept;
                Kept = Entry;
            }
            Entry = Next;
        }
        Directory->HashBuckets[Bucket] = Kept;
    }
    ObpReleaseGlobalLock(OldIrql);
    ObpDereferenceObjectHeaderNameInfoList(List);
}

// The compiler swaps r8 and r9 and places the next-bucket block at the loop tail.
void ObpDetachAllTitleNamedObjects(void) {
    POBJECT_DIRECTORY Directory;
    POBJECT_HEADER_NAME_INFO List;
    POBJECT_HEADER_NAME_INFO Entry;
    POBJECT_HEADER_NAME_INFO Next;
    POBJECT_HEADER_NAME_INFO Previous;
    POBJECT_HEADER Header;
    ULONG Bucket;
    KIRQL OldIrql;

    OldIrql = ObpAcquireGlobalLock();
    List = NULL;
    Directory = ObpRootDirectoryObject;
    Bucket = 0;
    // Walk depth-first. The name record and bucket index lead back to the parent.
    Entry = Directory->HashBuckets[Bucket];
BeginBucket:
    Previous = NULL;
    for (;;) {
        while (!Entry) {
            if (++Bucket == OB_DIRECTORY_BUCKETS) {
                if (Directory == ObpRootDirectoryObject) {
                    break;
                }
                Previous = (POBJECT_HEADER_NAME_INFO)OBJECT_TO_HEADER(Directory) - 1;
                Bucket = OBJECT_TO_HEADER(Directory)->NameHashIndex;
                Entry = Previous->ChainLink;
                Directory = Previous->Directory;
            } else {
                Entry = Directory->HashBuckets[Bucket];
                goto BeginBucket;
            }
        }
        if (!Entry) {
            break;
        }
        Header = NAME_INFO_TO_HEADER(Entry);
        Next = Entry->ChainLink;
        if (Header->Flags & OB_FLAG_TITLE) {
            if (!Previous) {
                Directory->HashBuckets[Bucket] = Next;
            } else {
                Previous->ChainLink = Next;
            }
            Entry->ChainLink = List;
            List = Entry;
            NAME_INFO_TO_HEADER(Entry)->Flags &= ~OB_FLAG_ATTACHED;
        } else if (Header->Type == &ObDirectoryObjectType) {
            Directory = (POBJECT_DIRECTORY)(Header + 1);
            Bucket = 0;
            Previous = NULL;
            Next = Directory->HashBuckets[Bucket];
        } else {
            Previous = Entry;
        }
        Entry = Next;
    }
    ObpReleaseGlobalLock(OldIrql);
    ObpDereferenceObjectHeaderNameInfoList(List);
}
