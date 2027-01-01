#include "ob_d/obref.h"
#include "ob_d/obdir.h"

#include <ntosrtl/assert.h>
#include <ex_d/thread.h>

void ObReferenceObject(PVOID Object) {
    _InterlockedIncrement(&OBJECT_TO_HEADER(Object)->PointerCount);
}

NTSTATUS ObReferenceObjectByName(PANSI_STRING ObjectName, ULONG Attributes, const OBJECT_TYPE* ObjectType,
                                 PVOID ParseContext, PVOID* Object) {
    return ObpReferenceObjectByName(NULL, ObjectName, Attributes, ObjectType, ParseContext, Object);
}

void ObDereferenceObject(PVOID Object) {
    POBJECT_HEADER Header = OBJECT_TO_HEADER(Object);
    PVOID Allocation;

    if (_InterlockedDecrement(&Header->PointerCount) == 0) {
        ASSERT(Header->HandleCount == 0);
        if (Header->Type->DeleteProcedure) {
            Header->Type->DeleteProcedure(Object);
        }

        if (Header->Flags & OB_FLAG_NAMED) {
            OBJECT_HEADER_NAME_INFO* NameInfo = (OBJECT_HEADER_NAME_INFO*)Header - 1;
            ASSERT(NameInfo->Directory == NULL);
            Allocation = NameInfo;
        } else {
            Allocation = Header;
        }
        Header->Type->FreeProcedure(Allocation);
    }
}

bool ObIsTitleObject(PVOID Object) {
    return (OBJECT_TO_HEADER(Object)->Flags & OB_FLAG_TITLE) != 0;
}

NTSTATUS ObOpenObjectByPointer(PVOID Object, HANDLE* Handle) {
    KIRQL OldIrql;
    HANDLE NewHandle;
    NTSTATUS Status;

    ObReferenceObject(Object);
    OldIrql = ObpAcquireGlobalLock();
    NewHandle = ObpCreateObjectHandle(ObpGetCurrentObjectHandleTable(), Object);
    ObpReleaseGlobalLock(OldIrql);
    if (NewHandle) {
        Status = STATUS_SUCCESS;
    } else {
        ObDereferenceObject(Object);
        Status = STATUS_INSUFFICIENT_RESOURCES;
    }
    *Handle = NewHandle;
    return Status;
}

NTSTATUS ObReferenceObjectByHandle(HANDLE Handle, const OBJECT_TYPE* ObjectType, PVOID* Object) {
    PVOID Found;
    NTSTATUS Status;

    if (Handle == (HANDLE)-2) {
        if (ObjectType == &ExThreadObjectType || !ObjectType) {
            Found = GetKPCR->CurrentThread;
            ObReferenceObject(Found);
            Status = STATUS_SUCCESS;
        } else {
            goto TypeMismatch;
        }
    } else {
        Found = ObpGetObjectHandleObject(ObpGetCurrentObjectHandleTable(), Handle, TRUE);
        if (Found) {
            if (ObjectType == OBJECT_TO_HEADER(Found)->Type || !ObjectType) {
                Status = STATUS_SUCCESS;
            } else {
                ObDereferenceObject(Found);
TypeMismatch:
                RtlRip(NULL, NULL, "Invalid handle type specified");
                Status = STATUS_OBJECT_TYPE_MISMATCH;
                Found = NULL;
            }
        } else {
            RtlRip(NULL, NULL, "Invalid handle specified");
            Status = STATUS_INVALID_HANDLE;
            Found = NULL;
        }
    }
    *Object = Found;
    return Status;
}

NTSTATUS ObOpenObjectByName(POBJECT_ATTRIBUTES ObjectAttributes, const OBJECT_TYPE* ObjectType,
                           PVOID ParseContext, HANDLE* Handle) {
    PVOID Object;
    KIRQL OldIrql;
    HANDLE NewHandle;
    NTSTATUS Status;

    Status = ObpReferenceObjectByName(ObjectAttributes->RootDirectory, ObjectAttributes->ObjectName,
                                     ObjectAttributes->Attributes, ObjectType, ParseContext, &Object);
    if (NT_SUCCESS(Status)) {
        OldIrql = ObpAcquireGlobalLock();
        NewHandle = ObpCreateObjectHandle(ObpGetCurrentObjectHandleTable(), Object);
        ObpReleaseGlobalLock(OldIrql);
        if (!NewHandle) {
            ObDereferenceObject(Object);
            Status = STATUS_INSUFFICIENT_RESOURCES;
        }
    } else {
        NewHandle = NULL;
    }
    *Handle = NewHandle;
    return Status;
}
