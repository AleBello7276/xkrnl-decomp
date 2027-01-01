#include "ntosrtl/assert.h"

#include <libcntd/stdio.h>
#include <ntosrtl/debug.h>
#include <ntosrtl/string.h>

void ExTerminateThread(NTSTATUS Status);
void RtlCaptureContext(PVOID Context);

void RtlAssert(const char* Expression, const char* File, ULONG Line, const char* Message) {
    // The debugger consumes the saved register context through the address printed below.
    __declspec(align(16)) UCHAR Context[0xA40];
    char Buffer[512];
    ANSI_STRING Text;

    RtlCaptureContext(Context);
    _snprintf(Buffer, sizeof(Buffer), "\n*** Assertion failed: %s%s\n***   Source File: %s, line %ld\n\n",
              Message ? Message : "", Expression, File, Line);
    Buffer[sizeof(Buffer) - 1] = '\0';
    RtlInitAnsiString(&Text, (PCHAR)Buffer);
    for (;;) {
        switch (DebugRtlAssert(&Text)) {
        case 'I':
        case 'i':
            return;
        case 'T':
        case 't':
            ExTerminateThread(STATUS_UNSUCCESSFUL);
        case 'B':
        case 'b':
            DbgPrint("Execute '.cxr %p' to dump context\n", Context);
            DbgBreakPoint();
            break;
        }
    }
}

void RtlRip(const char* ApiName, const char* Expression, const char* Message) {
    char Buffer[512];
    ANSI_STRING Text;

    _snprintf(Buffer, sizeof(Buffer), "%s%s%s%s%s%s", ApiName ? ApiName : "", ApiName ? ": " : "",
              Expression ? "(" : "", Expression ? Expression : "", Expression ? ") " : "",
              Message ? Message : (Expression ? "failed" : "unexpected failure"));
    Buffer[sizeof(Buffer) - 1] = '\0';
    RtlInitAnsiString(&Text, (PCHAR)Buffer);
    DebugRtlRip(&Text);
}
