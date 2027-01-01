#pragma once

#include "ke_d/dispatcher.h"

typedef enum _EVENT_TYPE {
    NotificationEvent,
    SynchronizationEvent
} EVENT_TYPE;

typedef struct _KEVENT {
    DISPATCHER_HEADER Header;
} KEVENT, *PKEVENT;

LONG KePulseEvent(PKEVENT Event, LONG Increment, BOOLEAN Wait);
LONG KeResetEvent(PKEVENT Event);
LONG KeSetEvent(PKEVENT Event, LONG Increment, BOOLEAN Wait);
void KeSetEventBoostPriority(PKEVENT Event, PKTHREAD* Thread);
void KeInitializeEvent(PKEVENT Event, EVENT_TYPE Type, BOOLEAN State);
