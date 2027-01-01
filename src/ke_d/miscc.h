#pragma once

#include <ke_d/dispatcher.h>

typedef void (*PKPROFILER_ISR)(PVOID Context, PVOID Registers, ULONG Argument);
typedef void (*PKPAGE_RELOCATION_NOTIFY)(ULONG_PTR Address, ULONG_PTR Target, ULONG Phase, PLONG Mode);
typedef void (*PKSWAP_NOTIFY)(PKTHREAD OldThread, PKTHREAD NewThread);

void KeEnterCriticalRegion(void);
void KeLeaveCriticalRegion(void);
ULONGLONG KeQueryInterruptTime(void);
void KeQuerySystemTime(PLARGE_INTEGER Time);
void KeCallAndBlockOnDpcRoutine(PKDEFERRED_ROUTINE Routine, PVOID Context, ULONG Number,
                                PVOID Argument1, PVOID Argument2);
int32_t KeGetCurrentProcessType(void);
void KeSetCurrentProcessType(UCHAR Type);
void KeSetProfilerISR(PKPROFILER_ISR Isr);
void KiHandleProfilerInterrupt(PVOID Context, PVOID Registers, ULONG Argument);
void KeSetPageRelocationCallback(PKPAGE_RELOCATION_NOTIFY Callback);
PKSWAP_NOTIFY KeRegisterSwapNotification(PKSWAP_NOTIFY Callback);
NTSTATUS KeCallAndWaitForDpcRoutine(PKDEFERRED_ROUTINE Routine, PVOID Context, ULONG Number,
                                    PVOID Argument1, PVOID Argument2);
NTSTATUS KeSetSystemTime(PLARGE_INTEGER NewTime, PLARGE_INTEGER OldTime);
