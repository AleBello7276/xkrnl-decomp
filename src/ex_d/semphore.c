#include "ex_d/synch.h"

#include <ke_d/semphobj.h>

const OBJECT_TYPE ExSemaphoreObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, NULL, NULL, NULL, 'ameS'
};

NTSTATUS NtCreateSemaphore(HANDLE* SemaphoreHandle, POBJECT_ATTRIBUTES ObjectAttributes, LONG InitialCount,
                           LONG MaximumCount) {
    PVOID Object;
    NTSTATUS Status;

    if (MaximumCount <= 0 || InitialCount < 0 || InitialCount > MaximumCount) {
        return STATUS_INVALID_PARAMETER;
    }
    Status = ObCreateObject(&ExSemaphoreObjectType, ObjectAttributes, sizeof(KSEMAPHORE), &Object);
    if (NT_SUCCESS(Status)) {
        PKSEMAPHORE Semaphore = Object;

        KeInitializeSemaphore(Semaphore, InitialCount, MaximumCount);
        Status = ObInsertObject(Semaphore, ObjectAttributes, 0, SemaphoreHandle);
    }
    return Status;
}

NTSTATUS NtQuerySemaphore(HANDLE SemaphoreHandle, PSEMAPHORE_BASIC_INFORMATION SemaphoreInformation) {
    PVOID Object;
    NTSTATUS Status;
    LONG CurrentCount;
    LONG MaximumCount;

    Status = ObReferenceObjectByHandle(SemaphoreHandle, &ExSemaphoreObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKSEMAPHORE Semaphore = Object;

        CurrentCount = Semaphore->Header.SignalState;
        MaximumCount = Semaphore->Limit;
        ObDereferenceObject(Semaphore);
        SemaphoreInformation->CurrentCount = CurrentCount;
        SemaphoreInformation->MaximumCount = MaximumCount;
    }
    return Status;
}

// The target has an extra self-move after the exception region and a separately split filter.
NTSTATUS NtReleaseSemaphore(HANDLE SemaphoreHandle, LONG ReleaseCount, PLONG PreviousCount) {
    PVOID Object;
    NTSTATUS Status;
    LONG Count;

    if (ReleaseCount <= 0) {
        return STATUS_INVALID_PARAMETER;
    }
    Status = ObReferenceObjectByHandle(SemaphoreHandle, &ExSemaphoreObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKSEMAPHORE Semaphore = Object;

        __try {
            Count = KeReleaseSemaphore(Semaphore, 1, ReleaseCount, FALSE);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ObDereferenceObject(Semaphore);
            return (NTSTATUS)_exception_code();
        }
        ObDereferenceObject(Semaphore);
        if (PreviousCount) {
            *PreviousCount = Count;
        }
    }
    return Status;
}
