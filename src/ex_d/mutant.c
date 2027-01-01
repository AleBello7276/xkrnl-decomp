#include "ex_d/synch.h"

#include <ke_d/mutntobj.h>

const OBJECT_TYPE ExMutantObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, ExpDeleteMutant, NULL, NULL, 'atuM'
};

void ExpDeleteMutant(PVOID Object) {
    KeReleaseMutant(Object, 1, TRUE, FALSE);
}

NTSTATUS NtCreateMutant(HANDLE* MutantHandle, POBJECT_ATTRIBUTES ObjectAttributes, BOOLEAN InitialOwner) {
    PVOID Object;
    NTSTATUS Status;

    Status = ObCreateObject(&ExMutantObjectType, ObjectAttributes, sizeof(KMUTANT), &Object);
    if (NT_SUCCESS(Status)) {
        PKMUTANT Mutant = Object;

        KeInitializeMutant(Mutant, InitialOwner);
        Status = ObInsertObject(Mutant, ObjectAttributes, 0, MutantHandle);
    }
    return Status;
}

NTSTATUS NtQueryMutant(HANDLE MutantHandle, PMUTANT_BASIC_INFORMATION MutantInformation) {
    PVOID Object;
    NTSTATUS Status;
    LONG CurrentCount;
    BOOLEAN OwnedByCaller;
    BOOLEAN AbandonedState;

    Status = ObReferenceObjectByHandle(MutantHandle, &ExMutantObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKMUTANT Mutant = Object;

        CurrentCount = Mutant->Header.SignalState;
        OwnedByCaller = (BOOLEAN)(Mutant->OwnerThread == GetKPCR->CurrentThread);
        AbandonedState = Mutant->Abandoned;
        ObDereferenceObject(Mutant);
        MutantInformation->CurrentCount = CurrentCount;
        MutantInformation->OwnedByCaller = OwnedByCaller;
        MutantInformation->AbandonedState = AbandonedState;
    }
    return Status;
}

// The target has an extra self-move after the exception region and a separately split filter.
NTSTATUS NtReleaseMutant(HANDLE MutantHandle, PLONG PreviousCount) {
    PVOID Object;
    NTSTATUS Status;
    LONG Count;

    Status = ObReferenceObjectByHandle(MutantHandle, &ExMutantObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKMUTANT Mutant = Object;

        __try {
            Count = KeReleaseMutant(Mutant, 1, FALSE, FALSE);
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            ObDereferenceObject(Mutant);
            return (NTSTATUS)_exception_code();
        }
        ObDereferenceObject(Mutant);
        if (PreviousCount) {
            *PreviousCount = Count;
        }
    }
    return Status;
}
