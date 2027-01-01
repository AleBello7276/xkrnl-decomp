#pragma once

#include "ke_d/dispatcher.h"

LONG KeQueryBasePriorityThread(PKTHREAD Thread);
void KeReadyThread(PKTHREAD Thread);
void KeRundownThread(void);
NTSTATUS KeInitializeThread(PKTHREAD Thread, PVOID StackBase, ULONG StackSize, ULONG TlsSize,
                            PVOID SystemRoutine, PVOID StartRoutine, PVOID StartContext, PKPROCESS Process);
BOOLEAN KeAlertThread(PKTHREAD Thread, UCHAR Mode);
ULONG KeAlertResumeThread(PKTHREAD Thread);
void KeBoostPriorityThread(PKTHREAD Thread, LONG Increment);
ULONG KeForceResumeThread(PKTHREAD Thread);
ULONG KeResumeThread(PKTHREAD Thread);
BOOLEAN KeSetApcQueueableThread(PKTHREAD Thread, BOOLEAN Queueable);
LONG KeSetBasePriorityThread(PKTHREAD Thread, LONG Increment);
BOOLEAN KeSetDisableBoostThread(PKTHREAD Thread, ULONG DisableBoost);
void KeSetPriorityClassThread(PKTHREAD Thread, BOOLEAN Title);
LONG KeSetPriorityThread(PKTHREAD Thread, LONG Priority);
ULONG KeSuspendThread(PKTHREAD Thread);
BOOLEAN KeTestAlertThread(UCHAR Mode);
