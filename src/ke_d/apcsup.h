#pragma once

#include <ke_d/dispatcher.h>

void KiInsertQueueApc(PKAPC Apc, LONG Increment);
void KiDeliverApc(void);
void KiDeliverUserApc(void);
