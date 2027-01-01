#pragma once

#include <types.h>

// Shared with callers that describe requests using private driver structures.
void IoCompleteRequest(PVOID Request, DWORD Priority);
void IoReleaseCancelSpinLock(void);
