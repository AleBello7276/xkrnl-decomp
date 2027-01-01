#include "ob_d/obtable.h"

#include <ntosrtl/assert.h>
#include <ex_d/pool.h>
#include <ke_d/miscc.h>
#include <ob_d/ob.h>

POBJECT_HANDLE_TABLE ObpGetCurrentObjectHandleTable(void) {
    if (KeGetCurrentProcessType() == OB_TITLE_PROCESS) {
        return &ObTitleObjectHandleTable;
    }
    return &ObSystemObjectHandleTable;
}

void ObpInitializeObjectHandleTable(POBJECT_HANDLE_TABLE Table, UCHAR ProcessType, UCHAR HandlePrefix,
                                    BOOLEAN Closing) {
    Table->ProcessType = ProcessType;
    Table->HandlePrefix = HandlePrefix;
    Table->Closing = Closing;
    Table->HandleCount = 0;
    Table->FirstFree = 0;
    Table->NextHandle = 0;
    Table->RootTable = NULL;
}

void ObResetTitleHandleTables(void) {
    ASSERT(ObTitleObjectHandleTable.NextHandle == 0);
    ASSERT(ObTitleThreadIdHandleTable.NextHandle == 0);
    ObTitleObjectHandleTable.Closing = FALSE;
    ObTitleThreadIdHandleTable.Closing = FALSE;
}

ULONG ObpExtendObjectHandleTable(POBJECT_HANDLE_TABLE Table) {
    ULONG NextHandle = Table->NextHandle;
    ULONG Count;
    ULONG Index;
    PULONG_PTR Block;
    PULONG_PTR* Root;
    ULONG Free;

    if (NextHandle >= OB_HANDLE_MASK) {
        return FALSE;
    }
    // The first eight block pointers fit in the table itself. Grow the root in groups of eight.
    Block = ExAllocatePoolTypeWithTag(OB_TABLE_BYTES, 'tHbO', Table->ProcessType);
    if (Block == NULL) {
        return FALSE;
    }
    if (NextHandle % (OB_TABLE_BYTES * OB_TABLE_GROWTH) == 0) {
        if (NextHandle == 0) {
            Root = Table->BuiltinRoot;
        } else {
            Count = NextHandle / OB_TABLE_BYTES;
            Root = ExAllocatePoolTypeWithTag((Count + OB_TABLE_GROWTH) * sizeof(*Root), 'rHbO',
                                              Table->ProcessType);
            if (!Root) {
                ExFreePool(Block);
                return FALSE;
            }
            memcpy(Root, Table->RootTable, Count * sizeof(*Root));
            if (Table->RootTable != Table->BuiltinRoot) {
                ExFreePool(Table->RootTable);
            }
        }
        Table->RootTable = Root;
    }

    Table->RootTable[NextHandle / OB_TABLE_BYTES] = Block;
    Table->FirstFree = NextHandle;
    Table->NextHandle = NextHandle + OB_TABLE_BYTES;
    // Free slots contain the offset of the next slot, tagged in the low bit.
    Free = NextHandle | OB_FREE_ENTRY;
    for (Index = 0; Index < OB_TABLE_ENTRIES; Index++) {
        Free += sizeof(*Block);
        Block[Index] = Free;
    }
    return TRUE;
}

static __forceinline PULONG_PTR ObpHandleEntry(POBJECT_HANDLE_TABLE Table, ULONG Offset) {
    return &Table->RootTable[Offset / OB_TABLE_BYTES][(Offset % OB_TABLE_BYTES) / sizeof(ULONG_PTR)];
}

HANDLE ObpCreateObjectHandle(POBJECT_HANDLE_TABLE Table, PVOID Object) {
    ULONG Offset;
    HANDLE Handle;
    PULONG_PTR Entry;

    ASSERT(Object != NULL);
    ASSERT(!((ULONG_PTR)Object & OB_FREE_ENTRY));
    ASSERT(!((ULONG_PTR)Object & OB_GUARDED_ENTRY));
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    KeAcquireSpinLockAtRaisedIrql(&Table->Lock);
    if (!Table->Closing && (Table->FirstFree != Table->NextHandle || ObpExtendObjectHandleTable(Table))) {
        Offset = Table->FirstFree;
        Entry = ObpHandleEntry(Table, Offset);
        ASSERT(*Entry & OB_FREE_ENTRY);
        Table->FirstFree = *Entry & ~OB_FREE_ENTRY;
        Table->HandleCount++;
        OBJECT_TO_HEADER(Object)->HandleCount++;
        *Entry = (ULONG_PTR)Object;
        Handle = (HANDLE)(((ULONG)Table->HandlePrefix << 24) | Offset);
    } else {
        Handle = NULL;
    }
    KeReleaseSpinLockFromRaisedIrql(&Table->Lock);
    return Handle;
}

static __forceinline PULONG_PTR ObpLookupHandleEntry(POBJECT_HANDLE_TABLE Table, HANDLE Handle, PULONG Offset) {
    if (((ULONG_PTR)Handle >> 24) != Table->HandlePrefix) {
        return NULL;
    }
    *Offset = (ULONG_PTR)Handle & (OB_HANDLE_MASK & ~3UL);
    if (*Offset >= Table->NextHandle) {
        return NULL;
    }
    return ObpHandleEntry(Table, *Offset);
}

// In both routines below, the original places the shared NULL result after the return.
// This build emits it just before the spin lock release.
PVOID ObpGetObjectHandleObject(POBJECT_HANDLE_TABLE Table, HANDLE Handle, ULONG Reference) {
    KIRQL OldIrql;
    ULONG Offset;
    PULONG_PTR Entry;
    PVOID Object;

    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfAcquireSpinLock(&Table->Lock);
    Entry = ObpLookupHandleEntry(Table, Handle, &Offset);
    if (Entry) {
        Object = (PVOID)(*Entry & ~OB_GUARDED_ENTRY);
        if ((ULONG_PTR)Object & OB_FREE_ENTRY) {
            Object = NULL;
        } else if (Reference) {
            ObReferenceObject(Object);
        }
    } else {
        Object = NULL;
    }
    KfReleaseSpinLock(&Table->Lock, OldIrql);
    return Object;
}

PVOID ObpDestroyObjectHandle(POBJECT_HANDLE_TABLE Table, HANDLE Handle) {
    PULONG_PTR Entry;
    ULONG_PTR Object;
    ULONG_PTR Untagged;
    ULONG Offset;

    Handle = (HANDLE)((ULONG_PTR)Handle & ~3UL);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    ASSERT(ObpGlobalLockPrcb == &GetKPCR->Prcb);
    KeAcquireSpinLockAtRaisedIrql(&Table->Lock);
    Entry = ObpLookupHandleEntry(Table, Handle, &Offset);
    if (Entry) {
        Object = *Entry;
        if (Object & OB_GUARDED_ENTRY) {
            RtlAssert("!ObpIsGuardedHandle(Object)", "e:\\bt\\14ed03\\core\\private\\flash\\ntos\\obx\\obtable.c",
                      617, NULL);
        }

        Untagged = Object & ~OB_GUARDED_ENTRY;
        if (!(Untagged & OB_FREE_ENTRY)) {
            Object = Untagged;
            *Entry = Table->FirstFree | OB_FREE_ENTRY;
            Table->FirstFree = Offset;
            Table->HandleCount--;
            goto Done;
        }
    }

    Object = 0;
Done:
    KeReleaseSpinLockFromRaisedIrql(&Table->Lock);
    return (PVOID)Object;
}
