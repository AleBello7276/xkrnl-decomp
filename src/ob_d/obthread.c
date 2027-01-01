#include "ob_d/obthread.h"
#include "ob_d/obtable.h"

#include <ke_d/miscc.h>

static __forceinline POBJECT_HANDLE_TABLE ObpThreadIdTable(int32_t ProcessType) {
    return ProcessType == OB_TITLE_PROCESS ? &ObTitleThreadIdHandleTable : &ObSystemThreadIdHandleTable;
}

NTSTATUS ObAllocateThreadId(PKTHREAD Thread) {
    POBJECT_HANDLE_TABLE Table;
    KIRQL OldIrql;
    HANDLE ThreadId;

    Table = ObpThreadIdTable(Thread->BaseProcessType);
    OldIrql = ObpAcquireGlobalLock();
    ThreadId = ObpCreateObjectHandle(Table, Thread);
    Thread->ThreadId = ThreadId;
    ObpReleaseGlobalLock(OldIrql);
    return ThreadId ? STATUS_SUCCESS : STATUS_INSUFFICIENT_RESOURCES;
}

void ObFreeThreadId(PKTHREAD Thread) {
    POBJECT_HANDLE_TABLE Table;
    POBJECT_HEADER Header;
    KIRQL OldIrql;

    Table = ObpThreadIdTable(Thread->BaseProcessType);
    OldIrql = ObpAcquireGlobalLock();
    if (Thread->ThreadId) {
        ObpDestroyObjectHandle(Table, Thread->ThreadId);
        Header = OBJECT_TO_HEADER(Thread);
        ASSERT(Header->HandleCount > 0);
        Header->HandleCount--;
    }
    ObpReleaseGlobalLock(OldIrql);
}

NTSTATUS ObpLookupThreadByThreadId(HANDLE ThreadId, PKTHREAD* Thread, POBJECT_HANDLE_TABLE Table) {
    *Thread = ObpGetObjectHandleObject(Table, ThreadId, TRUE);
    return *Thread ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

NTSTATUS ObLookupAnyThreadByThreadId(HANDLE ThreadId, PKTHREAD* Thread) {
    POBJECT_HANDLE_TABLE Table;

    // ObInitializeSystem assigns 0xF9 to the title thread ID table.
    if (((ULONG_PTR)ThreadId & ~OB_HANDLE_MASK) == 0xF9000000) {
        Table = &ObTitleThreadIdHandleTable;
    } else {
        Table = &ObSystemThreadIdHandleTable;
    }
    return ObpLookupThreadByThreadId(ThreadId, Thread, Table);
}

NTSTATUS ObLookupThreadByThreadId(HANDLE ThreadId, PKTHREAD* Thread) {
    return ObpLookupThreadByThreadId(ThreadId, Thread, ObpThreadIdTable(KeGetCurrentProcessType()));
}
