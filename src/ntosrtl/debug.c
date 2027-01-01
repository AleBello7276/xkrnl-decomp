#include "ntosrtl/debug.h"

#include <libcntd/stdio.h>
#include <ntosrtl/imagedir.h>

NTSTATUS DbgPrint(const char* Format, ...) {
    char Buffer[512];
    ANSI_STRING Message;
    va_list Args;
    int Length;
    NTSTATUS Status;

    __va_start(&Args, Format);
    Length = _vsnprintf(Buffer, sizeof(Buffer), Format, Args);
    va_end(Args);
    if (Length == -1) {
        Length = sizeof(Buffer);
        Buffer[Length - 1] = '\n';
    }
    Message.Buffer = Buffer;
    Message.Length = (USHORT)Length;
    Status = DebugPrint(&Message);
    if (Status == STATUS_BREAKPOINT) {
        DbgBreakPointWithStatus(1);
        Status = STATUS_SUCCESS;
    }
    return Status;
}

ULONG DbgPrompt(const char* Prompt, char* Response, USHORT Length) {
    ANSI_STRING Input;
    ANSI_STRING Output;

    Output.MaximumLength = Length;
    Output.Buffer = Response;
    Input.Length = (USHORT)strlen(Prompt);
    Input.Buffer = (PCHAR)Prompt;
    return DebugPrompt(&Input, &Output);
}

void DbgLoadImageSymbols(PANSI_STRING Name, PVOID Base, ULONG_PTR ProcessId) {
    KD_SYMBOLS_INFO Symbols;
    PIMAGE_NT_HEADERS Headers;

    Symbols.BaseOfDll = Base;
    Symbols.ProcessId = ProcessId;
    Headers = RtlImageNtHeader(Base);
    if (Headers) {
        Symbols.CheckSum = _byteswap_ulong(Headers->CheckSum);
        Symbols.SizeOfImage = _byteswap_ulong(Headers->SizeOfImage);
    } else {
        Symbols.CheckSum = 0;
        Symbols.SizeOfImage = 0;
    }
    DebugLoadImageSymbols(Name, &Symbols);
}

void DbgUnLoadImageSymbols(PANSI_STRING Name, PVOID Base, ULONG_PTR ProcessId, ULONG SizeOfImage) {
    KD_SYMBOLS_INFO Symbols;

    Symbols.BaseOfDll = Base;
    Symbols.ProcessId = ProcessId;
    Symbols.CheckSum = 0;
    Symbols.SizeOfImage = SizeOfImage;
    DebugUnLoadImageSymbols(Name, &Symbols);
}
