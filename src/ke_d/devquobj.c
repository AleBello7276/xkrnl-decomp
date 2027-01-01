#include "ke_d/devquobj.h"

#include "intrinsics.h"
#include "ke_d/dispatcher.h"
#include "ke_d/spinlock.h"

enum { DeviceQueueObject = 0x14 };

bool KeInsertDeviceQueue(PKDEVICE_QUEUE DeviceQueue, PKDEVICE_QUEUE_ENTRY Entry) {
    bool Inserted;

    ASSERT(DeviceQueue->Type == DeviceQueueObject);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&DeviceQueue->Lock);
    if (DeviceQueue->Busy) {
        PLIST_ENTRY Head = &DeviceQueue->DeviceListHead;
        PLIST_ENTRY Tail = Head->Blink;
        Entry->DeviceListEntry.Flink = Head;
        Entry->DeviceListEntry.Blink = Tail;
        Tail->Flink = &Entry->DeviceListEntry;
        Head->Blink = &Entry->DeviceListEntry;
        Inserted = TRUE;
    } else {
        DeviceQueue->Busy = TRUE;
        Inserted = FALSE;
    }
    Entry->Inserted = Inserted;
    KeReleaseSpinLockFromRaisedIrql(&DeviceQueue->Lock);
    return Inserted;
}

bool KeInsertByKeyDeviceQueue(PKDEVICE_QUEUE DeviceQueue, PKDEVICE_QUEUE_ENTRY Entry, ULONG SortKey) {
    bool Inserted;

    ASSERT(DeviceQueue->Type == DeviceQueueObject);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&DeviceQueue->Lock);
    Entry->SortKey = SortKey;
    if (DeviceQueue->Busy) {
        PLIST_ENTRY Head = &DeviceQueue->DeviceListHead;
        PLIST_ENTRY Position;
        PLIST_ENTRY Previous;
        PLIST_ENTRY Next;
        Inserted = TRUE;
        for (Position = Head->Flink; Position != Head; Position = Position->Flink) {
            if (SortKey < CONTAINING_RECORD(Position, KDEVICE_QUEUE_ENTRY, DeviceListEntry)->SortKey) {
                break;
            }
        }
        Previous = Position->Blink;
        Next = Previous->Flink;
        Entry->DeviceListEntry.Blink = Previous;
        Entry->DeviceListEntry.Flink = Next;
        Next->Blink = &Entry->DeviceListEntry;
        Previous->Flink = &Entry->DeviceListEntry;
    } else {
        DeviceQueue->Busy = TRUE;
        Inserted = FALSE;
    }
    Entry->Inserted = Inserted;
    KeReleaseSpinLockFromRaisedIrql(&DeviceQueue->Lock);
    return Inserted;
}

BOOLEAN KeRemoveEntryDeviceQueue(PKDEVICE_QUEUE DeviceQueue, PKDEVICE_QUEUE_ENTRY Entry) {
    KIRQL OldIrql;
    BOOLEAN Inserted;

    ASSERT(DeviceQueue->Type == DeviceQueueObject);
    ASSERT(GetKPCR->m_currentIrql <= DISPATCH_LEVEL);
    OldIrql = KfAcquireSpinLock(&DeviceQueue->Lock);
    Inserted = Entry->Inserted;
    if (Inserted) {
        Entry->Inserted = FALSE;
        RemoveEntryList(&Entry->DeviceListEntry);
    }
    KfReleaseSpinLock(&DeviceQueue->Lock, OldIrql);
    return Inserted;
}

void KeInitializeDeviceQueue(PKDEVICE_QUEUE DeviceQueue) {
    PLIST_ENTRY Head = &DeviceQueue->DeviceListHead;
    DeviceQueue->Type = DeviceQueueObject;
    Head->Flink = Head;
    Head->Blink = Head;
    DeviceQueue->Lock = 0;
    DeviceQueue->Busy = FALSE;
}

PKDEVICE_QUEUE_ENTRY KeRemoveDeviceQueue(PKDEVICE_QUEUE DeviceQueue) {
    PLIST_ENTRY Head;
    PKDEVICE_QUEUE_ENTRY Entry;

    ASSERT(DeviceQueue->Type == DeviceQueueObject);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&DeviceQueue->Lock);
    ASSERT(DeviceQueue->Busy);
    Head = &DeviceQueue->DeviceListHead;
    if (Head->Flink == Head) {
        DeviceQueue->Busy = FALSE;
        Entry = NULL;
    } else {
        PLIST_ENTRY First = Head->Flink;
        RemoveEntryList(First);
        Entry = CONTAINING_RECORD(First, KDEVICE_QUEUE_ENTRY, DeviceListEntry);
        Entry->Inserted = FALSE;
    }
    KeReleaseSpinLockFromRaisedIrql(&DeviceQueue->Lock);
    return Entry;
}

PKDEVICE_QUEUE_ENTRY KeRemoveByKeyDeviceQueue(PKDEVICE_QUEUE DeviceQueue, ULONG SortKey) {
    PLIST_ENTRY Head;
    PLIST_ENTRY Position;
    PKDEVICE_QUEUE_ENTRY Entry;

    ASSERT(DeviceQueue->Type == DeviceQueueObject);
    ASSERT(GetKPCR->m_currentIrql == DISPATCH_LEVEL);
    KeAcquireSpinLockAtRaisedIrql(&DeviceQueue->Lock);
    ASSERT(DeviceQueue->Busy);
    Head = &DeviceQueue->DeviceListHead;
    Entry = NULL;
    if (Head->Flink == Head) {
        DeviceQueue->Busy = FALSE;
    } else {
        // The original keeps scanning after unlinking each qualifying entry.
        for (Position = Head->Flink; Position != Head; Position = Position->Flink) {
            Entry = CONTAINING_RECORD(Position, KDEVICE_QUEUE_ENTRY, DeviceListEntry);
            if (SortKey <= Entry->SortKey) {
                RemoveEntryList(Position);
                Entry->Inserted = FALSE;
            }
        }
        Position = Head->Flink;
        Entry = CONTAINING_RECORD(Position, KDEVICE_QUEUE_ENTRY, DeviceListEntry);
        RemoveEntryList(Position);
        Entry->Inserted = FALSE;
    }
    KeReleaseSpinLockFromRaisedIrql(&DeviceQueue->Lock);
    return Entry;
}
