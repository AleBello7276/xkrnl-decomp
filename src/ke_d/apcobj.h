#pragma once

#include "ke_d/dispatcher.h"

void KeInitializeApc(PKAPC Apc, PKTHREAD Thread, PKKERNEL_ROUTINE KernelRoutine,
                     PKRUNDOWN_ROUTINE RundownRoutine, PKNORMAL_ROUTINE NormalRoutine, UCHAR ApcMode,
                     PVOID NormalContext);
PLIST_ENTRY KeFlushQueueApc(PKTHREAD Thread, UCHAR ApcMode);
BOOLEAN KeInsertQueueApc(PKAPC Apc, PVOID SystemArgument1, PVOID SystemArgument2, LONG Increment);
BOOLEAN KeRemoveQueueApc(PKAPC Apc);
