#pragma once

#include "ke_d/dispatcher.h"

PLARGE_INTEGER KiComputeWaitInterval(PLARGE_INTEGER OriginalTime, PLARGE_INTEGER DueTime,
                                     PLARGE_INTEGER NewTime);
NTSTATUS KiSwapWaitingThread(void);
void KiAdjustQuantumThread(PKTHREAD Thread);
NTSTATUS KeDelayExecutionThread(UCHAR WaitMode, BOOLEAN Alertable, PLARGE_INTEGER Interval);
NTSTATUS KeWaitForMultipleObjects(ULONG Count, PVOID* Objects, LONG WaitType, ULONG WaitReason,
                                  UCHAR WaitMode, BOOLEAN Alertable, PLARGE_INTEGER Timeout,
                                  PKWAIT_BLOCK WaitBlockArray);
NTSTATUS KeWaitForSingleObject(PVOID Object, ULONG WaitReason, UCHAR WaitMode, BOOLEAN Alertable,
                               PLARGE_INTEGER Timeout);
