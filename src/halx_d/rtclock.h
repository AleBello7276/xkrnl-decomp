#pragma once

#include <krnl.h>

void HalAcquireRealTimeClockLock(void);
void HalReleaseRealTimeClockLock(void);
NTSTATUS HalQueryRealTimeClock(PLARGE_INTEGER Time);
NTSTATUS HalQueryRealTimeClockAlarm(PLARGE_INTEGER Alarm);
NTSTATUS HalSetRealTimeClock(PLARGE_INTEGER Time);
NTSTATUS HalSetRealTimeClockAlarm(PLARGE_INTEGER Time, PLARGE_INTEGER Interval, UCHAR Type);
void HalSetPowerLossRecovery(bool Enabled);
void HalInitializePowerLossRecovery(void);
bool HalFinalizePowerLossRecovery(void);
