#include "ob_d/ob.h"

#include <ke_d/miscc.h>
#include <ob_d/obmanage.h>

static __forceinline void ObpInitializeObjectHeader(POBJECT_HEADER Header, const OBJECT_TYPE* ObjectType,
                                                    ULONG Flags, PVOID* Object) {
    Header->PointerCount = 1;
    Header->HandleCount = 0;
    Header->Type = ObjectType;
    Header->Flags = Flags;
    *Object = Header + 1;
}

// The original uses a different allocation of r24-r27 for the flags and arguments.
NTSTATUS ObCreateObject(const OBJECT_TYPE* ObjectType, POBJECT_ATTRIBUTES ObjectAttributes,
                        ULONG ObjectBodySize, PVOID* Object) {
    POBJECT_HEADER Header;
    POBJECT_HEADER_NAME_INFO NameInfo;
    ANSI_STRING RemainingName;
    ANSI_STRING Element;
    ULONG ProcessType;
    ULONG Flags = 0;

    *Object = NULL;
    if ((ObjectAttributes && (ObjectAttributes->Attributes & OBJ_TITLE)) ||
        ((!ObjectAttributes || !(ObjectAttributes->Attributes & OBJ_SYSTEM)) &&
         KeGetCurrentProcessType() == OB_TITLE_PROCESS)) {
        ProcessType = OB_TITLE_PROCESS;
        Flags = OB_FLAG_TITLE;
    } else {
        ProcessType = OB_SYSTEM_PROCESS;
    }
    if (ObjectAttributes && ObjectAttributes->ObjectName) {
        RemainingName = *ObjectAttributes->ObjectName;
        Element.Buffer = NULL;
        Element.Length = 0;
        while (RemainingName.Length) {
            ObDissectName(RemainingName, &Element, &RemainingName);
            if (RemainingName.Length && RemainingName.Buffer[0] == '\\') {
                return STATUS_OBJECT_NAME_INVALID;
            }
        }
        if (!Element.Length) {
            return STATUS_OBJECT_NAME_INVALID;
        }
        // The name record precedes the header. Its string follows the aligned body.
        ObjectBodySize = ALIGN_UP(ObjectBodySize, 4);
        NameInfo = ObjectType->AllocateProcedure(sizeof(*NameInfo) + sizeof(*Header) + ObjectBodySize +
                                                 Element.Length, ObjectType->PoolTag, ProcessType);
        if (!NameInfo) {
            goto NoMemory;
        }
        Header = NAME_INFO_TO_HEADER(NameInfo);
        NameInfo->ChainLink = NULL;
        NameInfo->Directory = NULL;
        NameInfo->Name.Buffer = (PCHAR)(Header + 1) + ObjectBodySize;
        NameInfo->Name.Length = Element.Length;
        NameInfo->Name.MaximumLength = Element.Length;
        memcpy(NameInfo->Name.Buffer, Element.Buffer, Element.Length);
        Flags |= OB_FLAG_NAMED;
        ObpInitializeObjectHeader(Header, ObjectType, Flags, Object);
        return STATUS_SUCCESS;
    } else {
        Header = ObjectType->AllocateProcedure(sizeof(*Header) + ObjectBodySize, ObjectType->PoolTag, ProcessType);
        if (!Header) {
NoMemory:
            return STATUS_INSUFFICIENT_RESOURCES;
        }
        ObpInitializeObjectHeader(Header, ObjectType, Flags, Object);
    }
    return STATUS_SUCCESS;
}

NTSTATUS ObInsertObject(PVOID Object, POBJECT_ATTRIBUTES ObjectAttributes, ULONG ObjectPointerBias,
                        HANDLE* Handle) {
    POBJECT_HANDLE_TABLE Table;
    POBJECT_DIRECTORY Directory;
    POBJECT_HEADER Header;
    POBJECT_HEADER_NAME_INFO NameInfo;
    PVOID InsertObject;
    PVOID Found;
    HANDLE NewHandle;
    ANSI_STRING RemainingName;
    ANSI_STRING Element;
    NTSTATUS Status;
    KIRQL OldIrql;
    ULONG Bucket;

    Table = ObpGetCurrentObjectHandleTable();
    OldIrql = ObpAcquireGlobalLock();
    NewHandle = NULL;
    InsertObject = Object;
    if (ObjectAttributes && ObjectAttributes->ObjectName) {
        HANDLE Root;

        RemainingName = *ObjectAttributes->ObjectName;
        ASSERT(RemainingName.Length != 0);
        Root = ObjectAttributes->RootDirectory;
        if (Root) {
            if (RemainingName.Buffer[0] == '\\') {
                Status = STATUS_OBJECT_NAME_INVALID;
                goto Done;
            }
            if (Root == OB_WIN32_DEVICES_DIRECTORY) {
                Directory = KeGetCurrentProcessType() == OB_TITLE_PROCESS ? ObpTitleWin32DevicesDirectoryObject
                                                                         : ObpSystemWin32DevicesDirectoryObject;
            } else if (Root == OB_WIN32_OBJECTS_DIRECTORY) {
                Directory = KeGetCurrentProcessType() == OB_TITLE_PROCESS ? ObpTitleWin32ObjectsDirectoryObject
                                                                         : ObpSystemWin32ObjectsDirectoryObject;
            } else {
                Directory = ObpGetObjectHandleObject(Table, Root, FALSE);
                if (!Directory) {
                    Status = STATUS_INVALID_HANDLE;
                    goto Done;
                }
                if (OBJECT_TO_HEADER(Directory)->Type != &ObDirectoryObjectType) {
                    Status = STATUS_OBJECT_TYPE_MISMATCH;
                    goto Done;
                }
            }
        } else {
            if (RemainingName.Buffer[0] != '\\') {
                Status = STATUS_OBJECT_NAME_INVALID;
                goto Done;
            }
            Directory = ObpRootDirectoryObject;
        }
        for (;;) {
            ObDissectName(RemainingName, &Element, &RemainingName);
            if (!ObpLookupElementNameInDirectory(Directory, &Element, TRUE, &Found)) {
                // The lookup failure path reloads the remaining length.
                if (((volatile ANSI_STRING*)&RemainingName)->Length) {
                    goto MissingPath;
                }
                if ((OBJECT_TO_HEADER(Directory)->Flags & OBJ_TITLE) &&
                    !(OBJECT_TO_HEADER(Object)->Flags & OBJ_TITLE)) {
                    Status = STATUS_ACCESS_DENIED;
                    goto Done;
                }
                break;
            }
            if (!RemainingName.Length) {
                if (ObjectAttributes->Attributes & OBJ_OPENIF) {
                    if (OBJECT_TO_HEADER(Found)->Type != OBJECT_TO_HEADER(Object)->Type) {
                        Status = STATUS_OBJECT_TYPE_MISMATCH;
                        goto Done;
                    }
                    InsertObject = Found;
                    Directory = NULL;
                    break;
                }
                Status = STATUS_OBJECT_NAME_COLLISION;
                goto Done;
            }
            Directory = Found;
            if (OBJECT_TO_HEADER(Directory)->Type != &ObDirectoryObjectType) {
MissingPath:
                Status = STATUS_OBJECT_PATH_NOT_FOUND;
                goto Done;
            }
        }
    } else {
        Directory = NULL;
    }

    NewHandle = ObpCreateObjectHandle(Table, InsertObject);
    if (!NewHandle) {
        Status = STATUS_INSUFFICIENT_RESOURCES;
        goto Done;
    }
    Header = OBJECT_TO_HEADER(InsertObject);
    _InterlockedExchangeAdd(&Header->PointerCount, ObjectPointerBias + 1);
    if (Directory) {
        NameInfo = (POBJECT_HEADER_NAME_INFO)OBJECT_TO_HEADER(Object) - 1;
        Bucket = ObpComputeHashIndex(&NameInfo->Name);
        Header->NameHashIndex = (UCHAR)Bucket;
        Header->Flags |= OB_FLAG_ATTACHED;
        NameInfo->Directory = Directory;
        NameInfo->ChainLink = Directory->HashBuckets[Bucket];
        Directory->HashBuckets[Bucket] = NameInfo;
        ObReferenceObject(Directory);
        ObReferenceObject(InsertObject);
    }
    if (ObjectAttributes && (ObjectAttributes->Attributes & OBJ_PERMANENT)) {
        Header->Flags |= OB_FLAG_PERMANENT;
    }
    Status = Object == InsertObject ? STATUS_SUCCESS : STATUS_OBJECT_NAME_EXISTS;
Done:
    ObpReleaseGlobalLock(OldIrql);
    ObDereferenceObject(Object);
    *Handle = NewHandle;
    return Status;
}
