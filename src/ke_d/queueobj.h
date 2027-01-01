#pragma once

#include "dispatcher.h"

typedef struct _KQUEUE {
    DISPATCHER_HEADER Header;
    LIST_ENTRY EntryListHead;
    ULONG CurrentCount;
    ULONG MaximumCount;
    LIST_ENTRY ThreadListHead;
} KQUEUE, *PKQUEUE;

PLIST_ENTRY KeRundownQueue(PKQUEUE Queue);
void KiActivateWaiterQueue(PKQUEUE Queue);
LONG KiInsertQueue(PKQUEUE Queue, PLIST_ENTRY Entry, ULONG Head);
void KeInitializeQueue(PKQUEUE Queue, ULONG Count);
LONG KeInsertQueue(PKQUEUE Queue, PLIST_ENTRY Entry);
LONG KeInsertHeadQueue(PKQUEUE Queue, PLIST_ENTRY Entry);
PLIST_ENTRY KeRemoveQueue(PKQUEUE Queue, UCHAR WaitMode, PLARGE_INTEGER Timeout);
