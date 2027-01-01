#include "halx_d/rtclock.h"

#include <ke_d/eventobj.h>
#include <ke_d/miscc.h>
#include <ntosrtl/critsect.h>
#include <ntosrtl/debug.h>

// The SMC millisecond epoch is 12,650,256,000 seconds after the NT epoch.
#define RTC_EPOCH_MS 12650256000000ULL
#define RTC_TICKS_PER_MS 10000
#define RTC_ALARM_FLAG 0x40000
#define RTC_ALARM_BOOT 0x8000
#define STATUS_RTC_INVALID ((NTSTATUS)0x40050001)

enum { SmcReadClock = 4, SmcWriteClock = 0x85, SmcWriteAlarm = 0x9B };

void HalSendSMCMessage(PVOID Request, PVOID Reply);
void HalGetPowerUpCause(PVOID Cause);
void HalPowerDownToBackgroundMode(void);
NTSTATUS ExGetXConfigSetting(ULONG Category, ULONG Setting, PVOID Buffer, ULONG Size, PULONG Returned);
NTSTATUS ExSetXConfigSetting(ULONG Category, ULONG Setting, PVOID Buffer, ULONG Size);
NTSTATUS ExReadModifyWriteXConfigSettingUlong(ULONG Category, ULONG Setting, ULONG AndMask, ULONG OrMask);

RTL_CRITICAL_SECTION HalpRealTimeClockLock = {
    SynchronizationEvent, 0, {sizeof(KEVENT) / sizeof(ULONG), 0}, 0,
    {&HalpRealTimeClockLock.WaitListHead, &HalpRealTimeClockLock.WaitListHead}, -1, 0, NULL
};
ULONG HalpRealTimeClockAlarmAtBoot;
ULONG HalpPowerLossRecoveryCount;
ULONG HalpRealTimeClockAlarm;

void HalAcquireRealTimeClockLock(void) {
    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    KeEnterCriticalRegion();
    RtlEnterCriticalSection(&HalpRealTimeClockLock);
}

void HalReleaseRealTimeClockLock(void) {
    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    RtlLeaveCriticalSection(&HalpRealTimeClockLock);
    KeLeaveCriticalRegion();
}

NTSTATUS HalQueryRealTimeClock(PLARGE_INTEGER Time) {
    UCHAR Request[16];
    UCHAR Reply[16];
    ULONGLONG Milliseconds;

    memset(Request, 0, sizeof(Request));
    Request[0] = SmcReadClock;
    HalSendSMCMessage(Request, Reply);
    // The SMC returns a little-endian 40-bit millisecond count.
    Milliseconds = Reply[5];
    Milliseconds = (Milliseconds << 8) + Reply[4];
    Milliseconds = (Milliseconds << 8) + Reply[3];
    Milliseconds = (Milliseconds << 8) + Reply[2];
    Milliseconds = (Milliseconds << 8) + Reply[1];
    Time->QuadPart = (Milliseconds + RTC_EPOCH_MS) * RTC_TICKS_PER_MS;
    return (Reply[6] & 1) ? STATUS_SUCCESS : STATUS_RTC_INVALID;
}

NTSTATUS HalQueryRealTimeClockAlarm(PLARGE_INTEGER Alarm) {
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    Status = ExGetXConfigSetting(10, 1, Alarm, sizeof(*Alarm), NULL);
    if (!NT_SUCCESS(Status)) {
        ASSERT(FALSE);
        Alarm->QuadPart = 0;
    }
    return Status;
}

void HalpSetRealTimeClockAlarm(ULONG Alarm, UCHAR Type) {
    UCHAR Request[16];

    ASSERT(Type == 0);
    memset(Request, 0, sizeof(Request));
    Request[0] = SmcWriteAlarm;
    Request[1] = (UCHAR)Alarm;
    Request[2] = (UCHAR)(Alarm >> 8);
    Request[3] = (UCHAR)(Alarm >> 16);
    Request[4] = (UCHAR)(Alarm >> 24);
    Request[5] = (Request[5] & ~1) | (Type & 1);
    HalSendSMCMessage(Request, NULL);
}

bool HalpGetRealTimeClockAlarmFlag(void) {
    ULONG Flags;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    Status = ExGetXConfigSetting(3, 12, &Flags, sizeof(Flags), NULL);
    if (!NT_SUCCESS(Status)) {
        ASSERT(FALSE);
        Flags = 0;
    }
    return (Flags & RTC_ALARM_FLAG) != 0;
}

void HalpSetRealTimeClockAlarmFlag(bool Enabled) {
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    Status = ExReadModifyWriteXConfigSettingUlong(3, 12, ~RTC_ALARM_FLAG, Enabled ? RTC_ALARM_FLAG : 0);
    ASSERT(NT_SUCCESS(Status));
}

NTSTATUS HalpSetRealTimeClockAlarmXConfigValue(PLARGE_INTEGER Alarm) {
    LARGE_INTEGER Zero;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    if (!Alarm) {
        Zero.QuadPart = 0;
        Alarm = &Zero;
    }
    Status = ExSetXConfigSetting(10, 1, Alarm, sizeof(*Alarm));
    ASSERT(NT_SUCCESS(Status));
    return Status;
}

void HalpReapplyPowerLossRecovery(void) {
    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (HalpPowerLossRecoveryCount && !HalpRealTimeClockAlarm) {
        HalpSetRealTimeClockAlarmFlag(TRUE);
        HalpSetRealTimeClockAlarm(1, 0);
    }
    HalReleaseRealTimeClockLock();
}

void HalSetPowerLossRecovery(bool Enabled) {
    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (Enabled) {
        if (!HalpPowerLossRecoveryCount && !HalpRealTimeClockAlarm) {
            HalpSetRealTimeClockAlarmFlag(TRUE);
            HalpSetRealTimeClockAlarm(1, 0);
        }
        HalpPowerLossRecoveryCount++;
    } else {
        ASSERT(HalpPowerLossRecoveryCount != 0);
        if (--HalpPowerLossRecoveryCount == 0 && !HalpRealTimeClockAlarm) {
            HalpSetRealTimeClockAlarmFlag(FALSE);
            HalpSetRealTimeClockAlarm(0, 0);
        }
    }
    HalReleaseRealTimeClockLock();
}

NTSTATUS HalSetRealTimeClock(PLARGE_INTEGER Time) {
    LONGLONG Milliseconds;
    UCHAR Request[16];

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    Milliseconds = (Time->QuadPart - RTC_EPOCH_MS * RTC_TICKS_PER_MS) / RTC_TICKS_PER_MS;
    if (Milliseconds & ~0xFFFFFFFFFFLL) {
        DbgPrint("HAL: invalid new real time clock time.\n");
        HalReleaseRealTimeClockLock();
        return STATUS_INVALID_PARAMETER;
    }
    memset(Request, 0, sizeof(Request));
    Request[0] = SmcWriteClock;
    Request[1] = (UCHAR)Milliseconds;
    Request[2] = (UCHAR)(Milliseconds >> 8);
    Request[3] = (UCHAR)(Milliseconds >> 16);
    Request[4] = (UCHAR)(Milliseconds >> 24);
    Request[5] = (UCHAR)(Milliseconds >> 32);
    HalSendSMCMessage(Request, NULL);
    HalReleaseRealTimeClockLock();
    HalpReapplyPowerLossRecovery();
    return STATUS_SUCCESS;
}

NTSTATUS HalSetRealTimeClockAlarm(PLARGE_INTEGER Time, PLARGE_INTEGER Interval, UCHAR Type) {
    LARGE_INTEGER Now;
    LONGLONG Alarm;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (Type != 0) {
        DbgPrint("HAL: invalid real time clock alarm type value.\n");
        HalReleaseRealTimeClockLock();
        return STATUS_INVALID_PARAMETER;
    }
    if (!Interval) {
        Alarm = 0;
    } else {
        if (Time) {
            Now = *Time;
        } else {
            Status = HalQueryRealTimeClock(&Now);
            if (!NT_SUCCESS(Status)) {
                HalReleaseRealTimeClockLock();
                return Status;
            }
        }
        Interval->QuadPart += Now.QuadPart;
        // Alarm hardware uses the upper 32 bits of the 40-bit clock.
        Alarm = ((Interval->QuadPart - RTC_EPOCH_MS * RTC_TICKS_PER_MS) / RTC_TICKS_PER_MS) >> 8;
        if (Alarm & ~0xFFFFFFFFLL) {
            DbgPrint("HAL: invalid real time clock alarm value.\n");
            HalReleaseRealTimeClockLock();
            return STATUS_INVALID_PARAMETER;
        }
    }
    if (HalpRealTimeClockAlarm != (ULONG)Alarm) {
        if (!HalpRealTimeClockAlarm) {
            HalpSetRealTimeClockAlarmFlag(TRUE);
        } else if (!Alarm && !HalpPowerLossRecoveryCount) {
            HalpSetRealTimeClockAlarmFlag(FALSE);
        }
        HalpRealTimeClockAlarm = (ULONG)Alarm;
        HalpSetRealTimeClockAlarm(!HalpRealTimeClockAlarm && HalpPowerLossRecoveryCount ? 1 : (ULONG)Alarm, Type);
        Status = HalpSetRealTimeClockAlarmXConfigValue(Interval);
        ASSERT(NT_SUCCESS(Status));
    }
    HalReleaseRealTimeClockLock();
    return STATUS_SUCCESS;
}

void HalInitializePowerLossRecovery(void) {
    UCHAR Cause[16];

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    ASSERT(!HalpRealTimeClockAlarmAtBoot);
    ASSERT(!HalpPowerLossRecoveryCount);
    ASSERT(!HalpRealTimeClockAlarm);
    if (HalpGetRealTimeClockAlarmFlag()) {
        HalSetPowerLossRecovery(TRUE);
        HalpRealTimeClockAlarmAtBoot = TRUE;
        HalGetPowerUpCause(Cause);
        if (Cause[1] == 0x15) {
            _InterlockedOr(&XboxHardwareInfo.Flags, RTC_ALARM_BOOT);
        }
    }
    HalReleaseRealTimeClockLock();
}

bool HalFinalizePowerLossRecovery(void) {
    bool Background = FALSE;
    NTSTATUS Status;

    ASSERT(GetKPCR->m_currentIrql == PASSIVE_LEVEL);
    HalAcquireRealTimeClockLock();
    if (HalpRealTimeClockAlarmAtBoot) {
        HalSetPowerLossRecovery(FALSE);
        if (!HalpRealTimeClockAlarm) {
            Status = HalpSetRealTimeClockAlarmXConfigValue(NULL);
            ASSERT(NT_SUCCESS(Status));
        }
        if (XboxHardwareInfo.Flags & RTC_ALARM_BOOT) {
            Background = TRUE;
            HalPowerDownToBackgroundMode();
        }
    }
    HalReleaseRealTimeClockLock();
    return Background;
}
