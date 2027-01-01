#pragma once

#include <ke_d/ipi.h>

typedef ULONG_PTR (*PKIPI_BROADCAST_WORKER)(ULONG_PTR Context);

void KiIpiGenericCallTarget(PKPRCB Source, PVOID Routine, PVOID Context, PVOID Barrier);
void KiIpiStallOnPacketTargets(void);
ULONG_PTR KeIpiGenericCall(PKIPI_BROADCAST_WORKER Routine, ULONG_PTR Context);
