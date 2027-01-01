#include "ob_d/oblink.h"

#include <ex_d/pool.h>
#include <io_d/fsapi.h>
#include <ke_d/miscc.h>
#include <ntosrtl/string.h>
#include <ob_d/obdir.h>
#include <ob_d/obhandle.h>
#include <ob_d/obmanage.h>
#include <ob_d/obref.h>

const OBJECT_TYPE ObSymbolicLinkObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, ObpDeleteSymbolicLink, NULL, &ObDefaultObject, 'bmyS'
};

NTSTATUS ObpResolveLinkTarget(PANSI_STRING Target, PVOID* Object) {
    ANSI_STRING RemainingName = *Target;
    ANSI_STRING Element;
    POBJECT_DIRECTORY Directory;
    POBJECT_HEADER Header;
    PVOID Found;
    NTSTATUS Status;
    KIRQL OldIrql;

    if (!RemainingName.Length || RemainingName.Buffer[0] != '\\') {
        return STATUS_INVALID_PARAMETER;
    }
    OldIrql = ObpAcquireGlobalLock();
    Directory = ObpRootDirectoryObject;
    for (;;) {
        ObDissectName(RemainingName, &Element, &RemainingName);
        if (RemainingName.Length && RemainingName.Buffer[0] == '\\') {
            break;
        }
        if (!ObpLookupElementNameInDirectory(Directory, &Element, TRUE, &Found)) {
            break;
        }
        Header = OBJECT_TO_HEADER(Found);
        if (!RemainingName.Length) {
            ObReferenceObject(Found);
            *Object = Found;
            ObpReleaseGlobalLock(OldIrql);
            return STATUS_SUCCESS;
        }
        if (Header->Type != &ObDirectoryObjectType) {
            if (!Header->Type->ParseProcedure) {
                break;
            }
            ObReferenceObject(Found);
            ObpReleaseGlobalLock(OldIrql);
            Status = Header->Type->ParseProcedure(Found, NULL, OBJ_CASE_INSENSITIVE, Target,
                                                 &RemainingName, NULL, Object);
            if (Status == STATUS_OBJECT_TYPE_MISMATCH) {
                OBJECT_ATTRIBUTES Attributes;
                IO_STATUS_BLOCK IoStatus;
                HANDLE Handle;

                Attributes.RootDirectory = NULL;
                Attributes.ObjectName = Target;
                Attributes.Attributes = OBJ_CASE_INSENSITIVE;
                Status = NtOpenFile(&Handle, 0, &Attributes, &IoStatus, 7, 1);
                if (NT_SUCCESS(Status)) {
                    Status = ObReferenceObjectByHandle(Handle, &IoFileObjectType, Object);
                    NtClose(Handle);
                }
            }
            ObDereferenceObject(Found);
            return Status;
        }
        Directory = Found;
    }
    ObpReleaseGlobalLock(OldIrql);
    return STATUS_INVALID_PARAMETER;
}

NTSTATUS ObpTranslateSymbolicLink(PANSI_STRING Name, POBJECT_DIRECTORY Directory, ULONG Attributes,
                                  PANSI_STRING Target, PVOID* Object) {
    ANSI_STRING RemainingName = *Name;
    ANSI_STRING Element;
    PVOID Found;
    POBJECT_HEADER Header;
    POBJECT_SYMBOLIC_LINK Link;
    NTSTATUS Status;

    // A nested link restarts translation at the root. Continue with the saved suffix.
    Target->Length = 0;
    for (;;) {
        ObDissectName(RemainingName, &Element, &RemainingName);
        if (RemainingName.Length && RemainingName.Buffer[0] == '\\') {
            return STATUS_INVALID_PARAMETER;
        }
        if (!ObpLookupElementNameInDirectory(Directory, &Element, FALSE, &Found)) {
            return STATUS_OBJECT_NAME_NOT_FOUND;
        }
        Header = OBJECT_TO_HEADER(Found);
        if (Header->Type == &ObSymbolicLinkObjectType) {
            do {
                Link = Found;
                if (!RemainingName.Length) {
                    return ObpTranslateSymbolicLink(&Link->LinkTarget, ObpRootDirectoryObject, Attributes,
                                                    Target, Object);
                }
                Status = ObpTranslateSymbolicLink(&Link->LinkTarget, ObpRootDirectoryObject, Attributes,
                                                 Target, &Found);
                if (!NT_SUCCESS(Status)) {
                    return Status;
                }
                Header = OBJECT_TO_HEADER(Found);
            } while (Header->Type == &ObSymbolicLinkObjectType);
        } else {
            if (Target->Length < Target->MaximumLength) {
                Target->Buffer[Target->Length] = '\\';
                Target->Length++;
            }
            RtlAppendStringToString(Target, &Element);
        }
        if (!RemainingName.Length) {
            *Object = Found;
            return STATUS_SUCCESS;
        }
        if (Header->Type != &ObDirectoryObjectType) {
            // A non-directory object consumes the remaining name as a single suffix.
            if (Target->Buffer[Target->Length - 1] != '\\' && Target->Length < Target->MaximumLength) {
                Target->Buffer[Target->Length] = '\\';
                Target->Length++;
            }
            RtlAppendStringToString(Target, &RemainingName);
            break;
        }
        Directory = Found;
    }
    *Object = Found;
    return STATUS_SUCCESS;
}

NTSTATUS ObTranslateSymbolicLink(POBJECT_ATTRIBUTES Attributes, PANSI_STRING Target) {
    PVOID Directory;
    KIRQL OldIrql;
    NTSTATUS Status;

    if (Attributes->RootDirectory == OB_WIN32_DEVICES_DIRECTORY) {
        Directory = KeGetCurrentProcessType() == OB_TITLE_PROCESS ? ObpTitleWin32DevicesDirectoryObject
                                                                 : ObpSystemWin32DevicesDirectoryObject;
    } else if (!Attributes->RootDirectory && Attributes->ObjectName->Length &&
               Attributes->ObjectName->Buffer[0] == '\\') {
        Directory = ObpRootDirectoryObject;
    } else {
        return STATUS_INVALID_PARAMETER;
    }
    OldIrql = ObpAcquireGlobalLock();
    Status = ObpTranslateSymbolicLink(Attributes->ObjectName, Directory, Attributes->Attributes, Target,
                                     &Directory);
    ObpReleaseGlobalLock(OldIrql);
    return Status;
}

NTSTATUS NtCreateSymbolicLinkObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes, PANSI_STRING Target) {
    POBJECT_SYMBOLIC_LINK Link;
    PVOID TargetObject;
    NTSTATUS Status;
    ULONG Length;
    PCHAR Buffer;

    Status = ObpResolveLinkTarget(Target, &TargetObject);
    if (!NT_SUCCESS(Status)) {
        return Status;
    }
    // Keep the target text in the same allocation as the link body.
    Length = Target->Length;
    Status = ObCreateObject(&ObSymbolicLinkObjectType, ObjectAttributes, sizeof(*Link) + Length,
                            (PVOID*)&Link);
    if (NT_SUCCESS(Status)) {
        Buffer = (PCHAR)(Link + 1);
        memcpy(Buffer, Target->Buffer, Length);
        Link->LinkTargetObject = TargetObject;
        Link->LinkTarget.Buffer = Buffer;
        Link->LinkTarget.Length = (USHORT)Length;
        Link->LinkTarget.MaximumLength = (USHORT)Length;
        Status = ObInsertObject(Link, ObjectAttributes, 0, Handle);
    } else {
        ObDereferenceObject(TargetObject);
    }
    return Status;
}

NTSTATUS NtOpenSymbolicLinkObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes) {
    return ObOpenObjectByName(ObjectAttributes, &ObSymbolicLinkObjectType, NULL, Handle);
}

NTSTATUS NtQuerySymbolicLinkObject(HANDLE Handle, PANSI_STRING Target, PULONG ReturnLength) {
    POBJECT_SYMBOLIC_LINK Link;
    NTSTATUS Status;
    ULONG Length;
    ULONG CopyLength;

    Status = ObReferenceObjectByHandle(Handle, &ObSymbolicLinkObjectType, (PVOID*)&Link);
    if (!NT_SUCCESS(Status)) {
        return Status;
    }
    Length = Link->LinkTarget.Length;
    CopyLength = Target->MaximumLength;
    if (Length <= CopyLength) {
        CopyLength = Length;
        Status = STATUS_SUCCESS;
    } else {
        Status = STATUS_BUFFER_TOO_SMALL;
    }
    memcpy(Target->Buffer, Link->LinkTarget.Buffer, CopyLength);
    Target->Length = (USHORT)CopyLength;
    ObDereferenceObject(Link);
    if (ReturnLength) {
        *ReturnLength = Length;
    }
    return Status;
}

void ObpDeleteSymbolicLink(PVOID Object) {
    ObDereferenceObject(((POBJECT_SYMBOLIC_LINK)Object)->LinkTargetObject);
}

NTSTATUS ObCreateSymbolicLink(PANSI_STRING Name, PANSI_STRING Target) {
    OBJECT_ATTRIBUTES Attributes;
    HANDLE Handle;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Attributes.RootDirectory = NULL;
    Attributes.Attributes = OBJ_PERMANENT | OBJ_CASE_INSENSITIVE;
    Attributes.ObjectName = Name;
    Status = NtCreateSymbolicLinkObject(&Handle, &Attributes, Target);
    if (NT_SUCCESS(Status)) {
        NtClose(Handle);
    }
    return Status;
}

NTSTATUS ObDeleteSymbolicLink(PANSI_STRING Name) {
    OBJECT_ATTRIBUTES Attributes;
    HANDLE Handle;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql < DISPATCH_LEVEL);
    Attributes.RootDirectory = NULL;
    Attributes.ObjectName = Name;
    Attributes.Attributes = OBJ_CASE_INSENSITIVE;
    Status = NtOpenSymbolicLinkObject(&Handle, &Attributes);
    if (NT_SUCCESS(Status)) {
        Status = NtMakeTemporaryObject(Handle);
        NtClose(Handle);
    }
    return Status;
}
