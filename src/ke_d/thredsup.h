#pragma once

#include "ke_d/dispatcher.h"

void KiInsertReadyList(PKTHREAD Thread, ULONG Head);
void KiQueueReadyThread(PKTHREAD Thread);
void KiSuspendThread(PVOID Context, PVOID Argument1, PVOID Argument2);
void KiThreadReaper(PKDPC Dpc, PVOID Context, PVOID Argument1, PVOID Argument2);
PKTHREAD KiFindReadyThread(PKPRCB Prcb, ULONG MinimumPriority);
void KiReadyThread(PKTHREAD Thread);
PKTHREAD KiSelectNextThread(PKPRCB Prcb);
void KiSetPriorityThread(PKTHREAD Thread, LONG Priority);
void KiSwitchProcessorThread(PKTHREAD Thread);
void KiSwitchProcessorThreadScanProcess(PKPROCESS Process);
void KiSwitchProcessorThreadScan(void);
void KiTerminateAsyncThread(PKAPC Apc, PKNORMAL_ROUTINE* NormalRoutine, PVOID* NormalContext,
                            PVOID* Argument1, PVOID* Argument2);
void KiProcessDeferredReadyList(ULONG DispatcherLocked);
