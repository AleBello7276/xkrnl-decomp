#pragma once

#include <ex_d/pool.h>
#include <ke_d/eventobj.h>
#include <ob_d/ob.h>

#define EXCEPTION_EXECUTE_HANDLER 1
ULONG _exception_code(void);

typedef struct _EVENT_BASIC_INFORMATION {
    EVENT_TYPE EventType;
    LONG EventState;
} EVENT_BASIC_INFORMATION, *PEVENT_BASIC_INFORMATION;

typedef struct _MUTANT_BASIC_INFORMATION {
    LONG CurrentCount;
    BOOLEAN OwnedByCaller;
    BOOLEAN AbandonedState;
} MUTANT_BASIC_INFORMATION, *PMUTANT_BASIC_INFORMATION;

typedef struct _SEMAPHORE_BASIC_INFORMATION {
    LONG CurrentCount;
    LONG MaximumCount;
} SEMAPHORE_BASIC_INFORMATION, *PSEMAPHORE_BASIC_INFORMATION;

extern const OBJECT_TYPE ExEventObjectType;
extern const OBJECT_TYPE ExMutantObjectType;
extern const OBJECT_TYPE ExSemaphoreObjectType;

NTSTATUS NtClearEvent(HANDLE EventHandle);
NTSTATUS NtPulseEvent(HANDLE EventHandle, PLONG PreviousState);
NTSTATUS NtQueryEvent(HANDLE EventHandle, PEVENT_BASIC_INFORMATION EventInformation);
NTSTATUS NtSetEvent(HANDLE EventHandle, PLONG PreviousState);
NTSTATUS NtCreateEvent(HANDLE* EventHandle, POBJECT_ATTRIBUTES ObjectAttributes, EVENT_TYPE EventType,
                       BOOLEAN InitialState);

void ExpDeleteMutant(PVOID Object);
NTSTATUS NtCreateMutant(HANDLE* MutantHandle, POBJECT_ATTRIBUTES ObjectAttributes, BOOLEAN InitialOwner);
NTSTATUS NtQueryMutant(HANDLE MutantHandle, PMUTANT_BASIC_INFORMATION MutantInformation);
NTSTATUS NtReleaseMutant(HANDLE MutantHandle, PLONG PreviousCount);

NTSTATUS NtCreateSemaphore(HANDLE* SemaphoreHandle, POBJECT_ATTRIBUTES ObjectAttributes, LONG InitialCount,
                           LONG MaximumCount);
NTSTATUS NtQuerySemaphore(HANDLE SemaphoreHandle, PSEMAPHORE_BASIC_INFORMATION SemaphoreInformation);
NTSTATUS NtReleaseSemaphore(HANDLE SemaphoreHandle, LONG ReleaseCount, PLONG PreviousCount);
