#pragma once

#include <ke_d/dispatcher.h>

NTSTATUS ObAllocateThreadId(PKTHREAD Thread);
void ObFreeThreadId(PKTHREAD Thread);
NTSTATUS ObLookupAnyThreadByThreadId(HANDLE ThreadId, PKTHREAD* Thread);
NTSTATUS ObLookupThreadByThreadId(HANDLE ThreadId, PKTHREAD* Thread);
