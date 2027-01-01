#pragma once

#include "resource.h"

void RtlEnterCriticalSection(PRTL_CRITICAL_SECTION CriticalSection);
void RtlLeaveCriticalSection(PRTL_CRITICAL_SECTION CriticalSection);
BOOLEAN RtlTryEnterCriticalSection(PRTL_CRITICAL_SECTION CriticalSection);
