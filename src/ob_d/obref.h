#pragma once

#include <ob_d/ob.h>

NTSTATUS ObpReferenceObjectByName(HANDLE RootDirectory, PANSI_STRING ObjectName, ULONG Attributes,
                                  const OBJECT_TYPE* ObjectType, PVOID ParseContext, PVOID* Object);
NTSTATUS ObReferenceObjectByName(PANSI_STRING ObjectName, ULONG Attributes, const OBJECT_TYPE* ObjectType,
                                 PVOID ParseContext, PVOID* Object);
NTSTATUS ObOpenObjectByPointer(PVOID Object, HANDLE* Handle);
NTSTATUS ObOpenObjectByName(POBJECT_ATTRIBUTES ObjectAttributes, const OBJECT_TYPE* ObjectType,
                           PVOID ParseContext, HANDLE* Handle);
