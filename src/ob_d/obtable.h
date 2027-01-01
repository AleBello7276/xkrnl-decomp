#pragma once

#include <ke_d/dispatcher.h>
#include <ke_d/spinlock.h>

enum {
    OB_TABLE_ENTRIES = 64,
    OB_TABLE_GROWTH = 8,
    OB_TABLE_BYTES = OB_TABLE_ENTRIES * sizeof(ULONG_PTR),
    OB_HANDLE_MASK = 0x00FFFFFF,
    OB_FREE_ENTRY = 1,
    OB_GUARDED_ENTRY = 2,
    OB_TITLE_PROCESS = 1,
    OB_SYSTEM_PROCESS = 2
};

enum {
    OB_FLAG_NAMED = 1,
    OB_FLAG_PERMANENT = 2,
    OB_FLAG_ATTACHED = 4,
    OB_FLAG_TITLE = 0x10
};

// Handles combine a table prefix in the high byte with a byte offset into the blocks.
typedef struct _OBJECT_HANDLE_TABLE {
    ULONG HandleCount;
    ULONG FirstFree;
    ULONG NextHandle;
    PULONG_PTR* RootTable;
    PULONG_PTR BuiltinRoot[OB_TABLE_GROWTH];
    KSPIN_LOCK Lock;
    UCHAR ProcessType;
    UCHAR HandlePrefix;
    BOOLEAN Closing;
} OBJECT_HANDLE_TABLE, *POBJECT_HANDLE_TABLE;

typedef struct _OBJECT_HEADER {
    volatile LONG PointerCount;
    volatile LONG HandleCount;
    const struct _OBJECT_TYPE* Type;
    USHORT Flags;
    UCHAR NameHashIndex;
    UCHAR Reserved0F;
} OBJECT_HEADER, *POBJECT_HEADER;

#define OBJECT_TO_HEADER(Object) ((POBJECT_HEADER)(Object) - 1)

extern OBJECT_HANDLE_TABLE ObSystemObjectHandleTable;
extern OBJECT_HANDLE_TABLE ObTitleObjectHandleTable;
extern OBJECT_HANDLE_TABLE ObSystemThreadIdHandleTable;
extern OBJECT_HANDLE_TABLE ObTitleThreadIdHandleTable;
extern KSPIN_LOCK ObpGlobalLock;
extern PKPRCB ObpGlobalLockPrcb;

static __forceinline KIRQL ObpAcquireGlobalLock(void) {
    KIRQL OldIrql = KfAcquireSpinLock(&ObpGlobalLock);
    ObpGlobalLockPrcb = &GetKPCR->Prcb;
    return OldIrql;
}

static __forceinline void ObpReleaseGlobalLock(KIRQL OldIrql) {
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    ObpGlobalLockPrcb = NULL;
    KfReleaseSpinLock(&ObpGlobalLock, OldIrql);
}

POBJECT_HANDLE_TABLE ObpGetCurrentObjectHandleTable(void);
void ObpInitializeObjectHandleTable(POBJECT_HANDLE_TABLE Table, UCHAR ProcessType, UCHAR HandlePrefix,
                                    BOOLEAN Closing);
void ObResetTitleHandleTables(void);
ULONG ObpExtendObjectHandleTable(POBJECT_HANDLE_TABLE Table);
HANDLE ObpCreateObjectHandle(POBJECT_HANDLE_TABLE Table, PVOID Object);
PVOID ObpGetObjectHandleObject(POBJECT_HANDLE_TABLE Table, HANDLE Handle, ULONG Reference);
PVOID ObpDestroyObjectHandle(POBJECT_HANDLE_TABLE Table, HANDLE Handle);
