#include "ex_d/synch.h"

const OBJECT_TYPE ExEventObjectType = {
    ExAllocatePoolTypeWithTag, ExFreePool, NULL, NULL, NULL, NULL, 'vevE'
};

NTSTATUS NtClearEvent(HANDLE EventHandle) {
    PVOID Object;
    NTSTATUS Status;

    Status = ObReferenceObjectByHandle(EventHandle, &ExEventObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKEVENT Event = Object;

        Event->Header.SignalState = 0;
        ObDereferenceObject(Event);
    }
    return Status;
}

NTSTATUS NtPulseEvent(HANDLE EventHandle, PLONG PreviousState) {
    PVOID Object;
    NTSTATUS Status;
    LONG State;

    Status = ObReferenceObjectByHandle(EventHandle, &ExEventObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKEVENT Event = Object;

        State = KePulseEvent(Event, 1, FALSE);
        ObDereferenceObject(Event);
        if (PreviousState) {
            *PreviousState = State;
        }
    }
    return Status;
}

NTSTATUS NtQueryEvent(HANDLE EventHandle, PEVENT_BASIC_INFORMATION EventInformation) {
    PVOID Object;
    NTSTATUS Status;
    EVENT_TYPE Type;
    LONG State;

    Status = ObReferenceObjectByHandle(EventHandle, &ExEventObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKEVENT Event = Object;

        State = Event->Header.SignalState;
        Type = (EVENT_TYPE)Event->Header.Type;
        ObDereferenceObject(Event);
        EventInformation->EventType = Type;
        EventInformation->EventState = State;
    }
    return Status;
}

NTSTATUS NtSetEvent(HANDLE EventHandle, PLONG PreviousState) {
    PVOID Object;
    NTSTATUS Status;
    LONG State;

    Status = ObReferenceObjectByHandle(EventHandle, &ExEventObjectType, &Object);
    if (NT_SUCCESS(Status)) {
        PKEVENT Event = Object;

        State = KeSetEvent(Event, 1, FALSE);
        ObDereferenceObject(Event);
        if (PreviousState) {
            *PreviousState = State;
        }
    }
    return Status;
}

NTSTATUS NtCreateEvent(HANDLE* EventHandle, POBJECT_ATTRIBUTES ObjectAttributes, EVENT_TYPE EventType,
                       BOOLEAN InitialState) {
    PVOID Object;
    NTSTATUS Status;

    if (EventType != NotificationEvent && EventType != SynchronizationEvent) {
        return STATUS_INVALID_PARAMETER;
    }
    Status = ObCreateObject(&ExEventObjectType, ObjectAttributes, sizeof(KEVENT), &Object);
    if (NT_SUCCESS(Status)) {
        PKEVENT Event = Object;
        DISPATCHER_HEADER* Header = &Event->Header;

        Header->Type = (UCHAR)EventType;
        Header->SignalState = InitialState;
        InitializeListHead(&Header->WaitListHead);
        Status = ObInsertObject(Event, ObjectAttributes, 0, EventHandle);
    }
    return Status;
}
