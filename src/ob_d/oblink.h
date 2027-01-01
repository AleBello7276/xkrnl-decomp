#pragma once

#include <ob_d/obdir.h>

typedef struct _OBJECT_SYMBOLIC_LINK {
    PVOID LinkTargetObject;
    ANSI_STRING LinkTarget;
} OBJECT_SYMBOLIC_LINK, *POBJECT_SYMBOLIC_LINK;

extern const OBJECT_TYPE ObSymbolicLinkObjectType;

NTSTATUS ObpResolveLinkTarget(PANSI_STRING Target, PVOID* Object);
NTSTATUS ObpTranslateSymbolicLink(PANSI_STRING Name, POBJECT_DIRECTORY Directory, ULONG Attributes,
                                  PANSI_STRING Target, PVOID* Object);
NTSTATUS ObTranslateSymbolicLink(POBJECT_ATTRIBUTES Attributes, PANSI_STRING Target);
NTSTATUS NtCreateSymbolicLinkObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes, PANSI_STRING Target);
NTSTATUS NtOpenSymbolicLinkObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes);
NTSTATUS NtQuerySymbolicLinkObject(HANDLE Handle, PANSI_STRING Target, PULONG ReturnLength);
void ObpDeleteSymbolicLink(PVOID Object);
NTSTATUS ObCreateSymbolicLink(PANSI_STRING Name, PANSI_STRING Target);
NTSTATUS ObDeleteSymbolicLink(PANSI_STRING Name);
