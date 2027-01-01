#pragma once

#include "ke_d/dispatcher.h"

void KiTimerListExpire(PLIST_ENTRY List, KIRQL Irql);
void KiTimerExpiration(ULONG StartTick);
