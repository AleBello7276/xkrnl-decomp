#pragma once

#include <ke_d/dispatcher.h>
#include <ob_d/ob.h>

extern const OBJECT_TYPE ExThreadObjectType;

struct _EX_THREAD_REGISTRATION;
typedef void (*PEX_THREAD_NOTIFICATION)(struct _EX_THREAD_REGISTRATION* Registration, PKTHREAD Thread,
                                       BOOLEAN Create);

typedef struct _EX_THREAD_REGISTRATION {
    PEX_THREAD_NOTIFICATION NotificationRoutine;
    LONG Priority;
    LIST_ENTRY ListEntry;
} EX_THREAD_REGISTRATION, *PEX_THREAD_REGISTRATION;

NTSTATUS NtResumeThread(HANDLE ThreadHandle, PULONG PreviousSuspendCount);
void ExCallThreadNotificationRoutines(PKTHREAD Thread, BOOLEAN Create);
void ExRegisterThreadNotification(PEX_THREAD_REGISTRATION Registration, ULONG Register);
