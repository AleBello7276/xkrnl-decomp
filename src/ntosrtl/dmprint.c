#include "dmprint.h"

#include <ke_d/dispatcher.h>
#include <libcntd/stdio.h>
#include <ntosrtl/debug.h>

char* strrchr(const char* String, int Character);

typedef struct _DM_PRINT_MESSAGE {
    USHORT Length;
    char* Buffer;
} DM_PRINT_MESSAGE;

// The prologue schedules the processor and timestamp reads in a different order.
// Callers supply a source path containing a backslash and its length.
int DmPrintHeader(char* Buffer, int Capacity, ULONG Mask, ULONG Print, ULONG Category,
                  const char* Path, int PathLength, int Line) {
    ULONGLONG Time = __mftb();
    USHORT Processor = GetKPCR->m_ProcessorNum;
    HANDLE ThreadId = GetKPCR->CurrentThread->ThreadId;
    const char* Name = "";
    const char* Cursor;
    int Count;

    if (Path && PathLength > 0) {
        Cursor = Path + PathLength;
        while (Cursor >= Path && *Cursor != '\\') {
            --Cursor;
        }
        if (*Cursor == '\\') {
            Name = Cursor + 1;
        }
    }
    Count = _snprintf(Buffer, Capacity, "%016I64x  %04x %08x %08x [%s(%05d)]: ",
                      Time, Processor, ThreadId, Category, Name, Line);
    return Count == -1 ? Capacity : Count;
}

void DmPrintData(ULONG Print, ULONG Category, const char* Path, int PathLength, int Line,
                 const char* Format, ...) {
    char Buffer[1024];
    DM_PRINT_MESSAGE Message;
    va_list Args;
    int Capacity;
    int Mask;
    int Length;
    int Remaining;
    int Count;

    Capacity = KdNotify(0x89, NULL);
    Mask = KdNotify(0x8A, NULL);
    if (!Capacity || !Mask) {
        if (!Print) {
            return;
        }
        Capacity = sizeof(Buffer);
    }
    if (Capacity > sizeof(Buffer)) {
        Capacity = sizeof(Buffer);
    }
    Length = DmPrintHeader(Buffer, Capacity, Mask, Print, Category, Path, PathLength, Line);
    if (Length < 0) {
        return;
    }
    Remaining = Capacity - Length;
    if (Capacity > 0) {
        __va_start(&Args, Format);
        Count = _vsnprintf(Buffer + Length, Remaining, Format, Args);
        va_end(Args);
        if (Count == -1) {
            Length += Remaining;
        } else {
            Length += Count;
        }
    }
    // The monitor counts the terminator and preserves a newline on truncation.
    if (++Length >= Capacity) {
        Length = Capacity;
        if (strrchr(Format, '\n')) {
            Buffer[Length - 2] = '\n';
        }
        Buffer[Length - 1] = '\0';
    }
    if (Mask & Category) {
        Message.Length = (USHORT)Length;
        Message.Buffer = Buffer;
        KdNotify(0x88, &Message);
    }
    if (Print) {
        DbgPrint("%s", Buffer);
    }
}
