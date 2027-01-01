#pragma once

#include <krnl.h>
#include <intrinsics.h>
#include <ke_d/ipi.h>
#include <ke_d/procobj.h>

typedef struct _DISPATCHER_HEADER {
    UCHAR Type;
    UCHAR Absolute;
    union {
        UCHAR Size;
        UCHAR ProcessType;
    };
    UCHAR Inserted;
    LONG SignalState;
    LIST_ENTRY WaitListHead;
} DISPATCHER_HEADER;

typedef struct _KTIMER {
    DISPATCHER_HEADER Header;
    LARGE_INTEGER DueTime;
    LIST_ENTRY TimerListEntry;
    PKDPC Dpc;
    LONG Period;
} KTIMER, *PKTIMER;

typedef struct _KWAIT_BLOCK {
    LIST_ENTRY WaitListEntry;
    struct _KTHREAD* Thread;
    PVOID Object;
    struct _KWAIT_BLOCK* NextWaitBlock;
    USHORT WaitKey;
    USHORT WaitType;
} KWAIT_BLOCK, *PKWAIT_BLOCK;

typedef struct _KSEMAPHORE {
    DISPATCHER_HEADER Header;
    LONG Limit;
} KSEMAPHORE, *PKSEMAPHORE;

struct _KAPC;
typedef void (*PKNORMAL_ROUTINE)(PVOID NormalContext, PVOID SystemArgument1, PVOID SystemArgument2);
typedef void (*PKKERNEL_ROUTINE)(struct _KAPC* Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* NormalContext,
                                PVOID* SystemArgument1, PVOID* SystemArgument2);
typedef void (*PKRUNDOWN_ROUTINE)(struct _KAPC* Apc);

typedef struct _KAPC {
    USHORT Type;
    UCHAR ApcMode;
    BOOLEAN Inserted;
    struct _KTHREAD* Thread;
    LIST_ENTRY ApcListEntry;
    PKKERNEL_ROUTINE KernelRoutine;
    PKRUNDOWN_ROUTINE RundownRoutine;
    PKNORMAL_ROUTINE NormalRoutine;
    PVOID NormalContext;
    PVOID SystemArgument1;
    PVOID SystemArgument2;
} KAPC, *PKAPC;

// Partial layout used by the dispatcher and time-slice accounting.
typedef struct _KTHREAD {
    DISPATCHER_HEADER Header;
    LIST_ENTRY MutantListHead;
    KTIMER Timer;                    // +0x18
    KWAIT_BLOCK TimerWaitBlock;      // +0x40
    ULONG KernelTime;
    PVOID StackBase;
    PVOID StackLimit;
    PVOID KernelStack;
    PVOID* TlsData;
    UCHAR State;
    BOOLEAN Alerted[2];
    BOOLEAN Alertable;
    UCHAR Priority;
    UCHAR Reserved71;
    UCHAR BaseProcessType;
    UCHAR ProcessType;
    LIST_ENTRY ApcListHead[2];       // +0x74
    PKPROCESS Process;
    BOOLEAN KernelApcInProgress;
    BOOLEAN KernelApcPending;
    BOOLEAN UserApcPending;
    BOOLEAN ApcQueueable;
    KSPIN_LOCK ApcQueueLock;
    UCHAR Reserved90[4];
    LIST_ENTRY WaitListEntry;
    ULONG MsrMask;
    NTSTATUS WaitStatus;             // +0xA0
    KIRQL WaitIrql;
    UCHAR WaitMode;
    BOOLEAN WaitNext;
    UCHAR WaitReason;
    PKWAIT_BLOCK WaitBlockList;
    UCHAR ReservedAC[4];
    volatile ULONG KernelApcDisable;
    LONG Quantum;
    signed char Saturation;
    UCHAR BasePriority;
    UCHAR PriorityDecrement;
    BOOLEAN DisableBoost;
    signed char SuspendCount;
    BOOLEAN Preempted;
    UCHAR ReservedBE;
    UCHAR CurrentProcessor;
    PKPRCB CurrentPrcb;              // +0xC0
    PKPRCB TargetPrcb;
    UCHAR MinimumPriority;
    UCHAR BasePriorityClass;
    UCHAR MaximumPriority;
    BOOLEAN Terminating;
    KSPIN_LOCK ActiveTimerListLock;
    PVOID InitialStack;
    KAPC SuspendApc;                 // +0xD4
    KSEMAPHORE SuspendSemaphore;     // +0xFC
    LIST_ENTRY ThreadListEntry;
    struct _KQUEUE* Queue;           // +0x118
    LIST_ENTRY QueueListEntry;
    UCHAR Reserved124[0x20];
    LIST_ENTRY ActiveTimerListHead;
    HANDLE ThreadId;
    UCHAR Reserved150[4];
    LIST_ENTRY IrpList;              // +0x154
    UCHAR Reserved15C[0x20];
    ULONG Reserved17C;
    UCHAR Reserved180[0x908];
    KAPC TerminateApc;               // +0xA88
    PVOID TlsSlots[];                // Variable length, follows the fixed 0xAB0 bytes.
} KTHREAD, *PKTHREAD;

enum { TIMER_TABLE_SIZE = 32 };
extern LIST_ENTRY KiTimerTableListHead[TIMER_TABLE_SIZE];
extern ULONG KeActiveProcessors;

KIRQL KeRaiseIrqlToDpcLevel(void);
KIRQL KfRaiseIrql(KIRQL Irql);
void KfLowerIrql(KIRQL Irql);
KIRQL KfLockDispatcherDatabase(void);
void KiLockDispatcherDatabaseAtRaisedIrql(void);
void KiUnlockDispatcherDatabaseFromRaisedIrql(void);
void KiUnlockDispatcherDatabase(KIRQL OldIrql);
void KiReleaseSpinLockAndExitDispatcher(KIRQL OldIrql, PKSPIN_LOCK Lock);
void KiWaitTest(PVOID Object, LONG Increment);
void KiUnwaitThread(PKTHREAD Thread, NTSTATUS WaitStatus, LONG Increment);
void KiRequestSoftwareInterrupt(KIRQL Irql);
ULONG KiInsertTreeTimer(PKTIMER Timer, LONGLONG DueTime);
ULONG KiReinsertTreeTimer(PKTIMER Timer, LARGE_INTEGER DueTime);
void RtlRaiseStatus(NTSTATUS Status);
__declspec(noreturn) void KeBugCheckEx(ULONG Code, ULONG_PTR Argument1, ULONG_PTR Argument2,
                                      ULONG_PTR Argument3, ULONG_PTR Argument4);

#define InitializeListHead(List)                                                                             \
    do {                                                                                                     \
        PLIST_ENTRY ListHead_ = (List);                                                                      \
        ListHead_->Flink = ListHead_;                                                                        \
        ListHead_->Blink = ListHead_;                                                                        \
    } while (0)

#define RemoveEntryList(List)                                                                                \
    do {                                                                                                     \
        PLIST_ENTRY Item_ = (List);                                                                          \
        PLIST_ENTRY Next_ = Item_->Flink;                                                                    \
        PLIST_ENTRY Previous_ = Item_->Blink;                                                                \
        Previous_->Flink = Next_;                                                                            \
        Next_->Blink = Previous_;                                                                            \
    } while (0)

static __forceinline void InsertHeadList(PLIST_ENTRY ListHead, PLIST_ENTRY Entry) {
    PLIST_ENTRY Next = ListHead->Flink;
    Entry->Blink = ListHead;
    Entry->Flink = Next;
    Next->Blink = Entry;
    ListHead->Flink = Entry;
}

static __forceinline void InsertTailList(PLIST_ENTRY ListHead, PLIST_ENTRY Entry) {
    PLIST_ENTRY Previous = ListHead->Blink;
    Entry->Flink = ListHead;
    Entry->Blink = Previous;
    Previous->Flink = Entry;
    ListHead->Blink = Entry;
}
