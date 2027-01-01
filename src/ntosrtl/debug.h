#pragma once

#include <krnl.h>

// Only the monitor callback used by file operations and formatted output is mapped.
typedef struct _KD_DEBUG_MONITOR {
    UCHAR Reserved[0x18];
    ULONG (*Notify)(ULONG Code, PVOID Data);
} KD_DEBUG_MONITOR;

extern PVOID KeDebugMonitorData;

static __forceinline ULONG KdNotify(ULONG Code, PVOID Data) {
    KD_DEBUG_MONITOR* Monitor = KeDebugMonitorData;
    return Monitor ? Monitor->Notify(Code, Data) : 0;
}

typedef struct _KD_SYMBOLS_INFO {
    PVOID BaseOfDll;
    ULONG_PTR ProcessId;
    ULONG CheckSum;
    ULONG SizeOfImage;
} KD_SYMBOLS_INFO;

NTSTATUS DbgPrint(const char* Format, ...);
ULONG DbgPrompt(const char* Prompt, char* Response, USHORT Length);
void DbgLoadImageSymbols(PANSI_STRING Name, PVOID Base, ULONG_PTR ProcessId);
void DbgUnLoadImageSymbols(PANSI_STRING Name, PVOID Base, ULONG_PTR ProcessId, ULONG SizeOfImage);

void DbgBreakPoint(void);
void DbgBreakPointWithStatus(ULONG Status);
ULONG DebugPrompt(PANSI_STRING Prompt, PANSI_STRING Response);
void DebugLoadImageSymbols(PANSI_STRING Name, KD_SYMBOLS_INFO* Symbols);
void DebugUnLoadImageSymbols(PANSI_STRING Name, KD_SYMBOLS_INFO* Symbols);
NTSTATUS DebugPrint(PANSI_STRING Message);
UCHAR DebugRtlAssert(PANSI_STRING Message);
void DebugRtlRip(PANSI_STRING Message);
