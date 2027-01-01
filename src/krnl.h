#pragma once

//
//  krnl defines and stuff
//

#include "init.h"
#include "intrinsics.h"
#include "ntstatus.h"
#include "types.h"

typedef ULONG_PTR KSPIN_LOCK;
typedef KSPIN_LOCK* PKSPIN_LOCK;

// IRQLs
typedef uint8_t KIRQL;
#define PASSIVE_LEVEL ((KIRQL)0)
#define LOW_LEVEL ((KIRQL)0)
#define APC_LEVEL ((KIRQL)1)
#define DISPATCH_LEVEL ((KIRQL)2)

#define IRQL_HIGH_LEVEL 0x7c

#define KERNEL_BASE_ADDRESS (PVOID)0x80040000

typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY* Flink;
    struct _LIST_ENTRY* Blink;
} LIST_ENTRY, *PLIST_ENTRY;

struct _KDPC;
typedef void (*PKDEFERRED_ROUTINE)(struct _KDPC* Dpc, void* DeferredContext, void* SystemArgument1,
                                   void* SystemArgument2);

typedef struct _KDPC {
    USHORT Type;
    UCHAR Inserted;
    UCHAR Number;
    LIST_ENTRY DpcListEntry;
    PKDEFERRED_ROUTINE DeferredRoutine;
    void* DeferredContext;
    void* SystemArgument1;
    void* SystemArgument2;
} KDPC, *PKDPC;

// Partial processor control block embedded at KPCR + 0x100.
typedef struct _KPRCB {
    struct _KTHREAD* CurrentThread;
    struct _KTHREAD* NextThread;
    struct _KTHREAD* IdleThread;
    UCHAR Number;
    UCHAR Reserved0D[3];
    ULONG SetMember;
    ULONG DpcTime;
    ULONG InterruptTime;
    UCHAR Reserved1C[8];
    PVOID CurrentPacket[3];
    volatile ULONG TargetSet;
    void (*WorkerRoutine)(struct _KPRCB*, PVOID, PVOID, PVOID);
    struct _KPRCB* volatile SignalDone;
    volatile ULONG RequestSummary;
    ULONG DpcInterruptRequested;
    KSPIN_LOCK DpcLock;
    LIST_ENTRY DpcListHead;
    PVOID DpcRoutineActive;
    KSPIN_LOCK PrcbLock;
    struct _KTHREAD* IdleSchedule;
    PLIST_ENTRY DeferredReadyListHead;
    ULONG ReadySummary;
    ULONG PriorityMask;
    LIST_ENTRY DispatcherReadyListHead[32];
    KDPC ThreadReaperDpc;
    LIST_ENTRY ThreadReaperListHead;
    KDPC SwitchProcessorDpc;
} KPRCB, *PKPRCB;

typedef struct _KPCR {
    PVOID* TlsData;
    UCHAR Reserved04[4];
    UCHAR DispatchInterruptPending;
    UCHAR ApcInterruptPending;
    UCHAR Reserved0A[2];
    UCHAR DpcProcessType;
    BOOLEAN QuantumEnd;
    UCHAR TimerRequest;
    UCHAR Reserved0F;
    struct _KTHREAD* FpuOwner;
    struct _KTHREAD* VmxOwner;
    KIRQL m_currentIrql;
    BOOLEAN BackgroundScheduling;
    BOOLEAN StartBackgroundScheduling;
    BOOLEAN StopBackgroundScheduling;
    ULONG TimerHand;
    UCHAR Reserved20[0x48];
    PVOID CurrentDpcRoutine;
    UCHAR Reserved6C[4];
    uint32_t m_stackPtr;
    UCHAR Reserved74[12];
    ULONG_PTR InterruptRoutine[32];  // +0x80
    union {
        KPRCB Prcb;
        struct _KTHREAD* CurrentThread;
        struct {
            uint32_t unk_0x100;
            char pad3[8];
            uint8_t m_ProcessorNum;
        };
    };
} KPCR;

typedef struct _STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR Buffer;
} STRING, ANSI_STRING, *PANSI_STRING;

typedef struct _MEMORY_DESCRIPTOR {
    uint32_t unk0;
    uint32_t unk1;
    uint32_t unk2;
    uint32_t unk3;
} MEMORY_DESCRIPTOR;

typedef struct _MMADDRESS_NODE {
    int unk0;
    int unk1;
    struct _MMADDRESS_NODE* m_parent;
    struct _MMADDRESS_NODE* m_leftLeaf;
    struct _MMADDRESS_NODE* m_rightLeaf;
} MMADDRESS_NODE;

// twi 31, r0, 0x19. The intrinsic keeps leaf and tail-call optimizations enabled.
#define ASSERT(Condition)                                                                                    \
    do {                                                                                                     \
        if (!(Condition)) {                                                                                  \
            __emit(0x0FE00019);                                                                              \
        }                                                                                                    \
    } while (0)

#define assert(expr)                                                                                         \
    if (!(expr)) {                                                                                           \
        __asm {twi 31, r0, 0x19}                                                                                \
    }

void* memcpy(void* dst, const void* src, size_t n);
void* memset(void* dst, int c, size_t n);
int memcmp(const void* a, const void* b, size_t n);

char* strcpy(char* dst, const char* src);
char* strcat(char* dst, const char* src);
int strcmp(const char* a, const char* b);
size_t strlen(const char* s);
