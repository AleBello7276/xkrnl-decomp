#pragma once

#include <krnl.h>

typedef struct _UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    WCHAR* Buffer;
} UNICODE_STRING;

void RtlInitAnsiString(ANSI_STRING* Destination, const CHAR* Source);
void RtlInitUnicodeString(UNICODE_STRING* Destination, const WCHAR* Source);
void RtlCopyString(STRING* Destination, const STRING* Source);
ULONG RtlUpperChar(ULONG Ch);
ULONG RtlLowerChar(ULONG Ch);
ULONG RtlUpcaseUnicodeChar(ULONG Ch);
ULONG RtlDowncaseUnicodeChar(ULONG Ch);
LONG RtlCompareStringN(const CHAR* String1, LONG Length1, const CHAR* String2, LONG Length2,
                       ULONG CaseInsensitive);
LONG RtlCompareString(const STRING* String1, const STRING* String2, ULONG CaseInsensitive);
LONG RtlCompareUnicodeStringN(const WCHAR* String1, LONG Length1, const WCHAR* String2, LONG Length2,
                              ULONG CaseInsensitive);
LONG RtlCompareUnicodeString(const UNICODE_STRING* String1, const UNICODE_STRING* String2,
                             ULONG CaseInsensitive);
NTSTATUS RtlAppendStringToString(STRING* Destination, const STRING* Source);
void RtlFreeAnsiString(ANSI_STRING* String);
void RtlCopyUnicodeString(UNICODE_STRING* Destination, const UNICODE_STRING* Source);
NTSTATUS RtlAppendUnicodeToString(UNICODE_STRING* Destination, const WCHAR* Source);
NTSTATUS RtlAppendUnicodeStringToString(UNICODE_STRING* Destination, const UNICODE_STRING* Source);
BOOLEAN RtlCreateUnicodeString(UNICODE_STRING* Destination, const WCHAR* Source);
NTSTATUS RtlMultiByteToUnicodeN(WCHAR* Unicode, ULONG MaxBytes, ULONG* BytesWritten, const CHAR* MultiByte,
                               ULONG Bytes);
NTSTATUS RtlMultiByteToUnicodeSize(ULONG* UnicodeSize, const CHAR* MultiByte, ULONG Bytes);
NTSTATUS RtlUnicodeToMultiByteSize(ULONG* MultiByteSize, const WCHAR* Unicode, ULONG Bytes);
NTSTATUS RtlUnicodeToMultiByteN(CHAR* MultiByte, ULONG MaxBytes, ULONG* BytesWritten, const WCHAR* Unicode,
                               ULONG Bytes);
LONG RtlCompareUtf8ToUnicode(const UCHAR* Utf8, ULONG Utf8Bytes, const UCHAR* String, ULONG Bytes,
                             ULONG Wide);
ULONG RtlUnicodeToUtf8Size(const UCHAR* Src, ULONG Bytes, ULONG Wide);
ULONG RtlUnicodeToUtf8(const UCHAR* Src, ULONG Bytes, ULONG Wide, UCHAR* Dst, ULONG Capacity);
NTSTATUS RtlAnsiStringToUnicodeString(UNICODE_STRING* Destination, const ANSI_STRING* Source,
                                      ULONG AllocateDestination);
NTSTATUS RtlUnicodeStringToAnsiString(ANSI_STRING* Destination, const UNICODE_STRING* Source,
                                      ULONG AllocateDestination);
