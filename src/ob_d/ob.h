#pragma once

#include <krnl.h>

enum {
    OBJ_PERMANENT = 0x10,
    OBJ_CASE_INSENSITIVE = 0x40,
    OBJ_OPENIF = 0x80,
    OBJ_TITLE = 0x1000,
    OBJ_SYSTEM = 0x2000
};

typedef struct _OBJECT_ATTRIBUTES {
    HANDLE RootDirectory;
    PANSI_STRING ObjectName;
    ULONG Attributes;
} OBJECT_ATTRIBUTES, *POBJECT_ATTRIBUTES;

typedef struct _OBJECT_TYPE {
    PVOID (*AllocateProcedure)(ULONG NumberOfBytes, ULONG Tag, ULONG PoolType);
    void (*FreeProcedure)(PVOID Block);
    void (*CloseProcedure)(PVOID Object, ULONG HandleCount);
    void (*DeleteProcedure)(PVOID Object);
    NTSTATUS (*ParseProcedure)(PVOID ParseObject, const struct _OBJECT_TYPE* ObjectType, ULONG Attributes,
                               PANSI_STRING CompleteName, PANSI_STRING RemainingName, PVOID ParseContext,
                               PVOID* Object);
    PVOID DefaultObject;
    ULONG PoolTag;
} OBJECT_TYPE;

NTSTATUS ObCreateObject(const OBJECT_TYPE* ObjectType, POBJECT_ATTRIBUTES ObjectAttributes,
                        ULONG ObjectBodySize, PVOID* Object);
NTSTATUS ObInsertObject(PVOID Object, POBJECT_ATTRIBUTES ObjectAttributes, ULONG ObjectPointerBias,
                        HANDLE* Handle);
NTSTATUS ObReferenceObjectByHandle(HANDLE Handle, const OBJECT_TYPE* ObjectType, PVOID* Object);
void ObReferenceObject(PVOID Object);
void ObDereferenceObject(PVOID Object);
bool ObIsTitleObject(PVOID Object);
