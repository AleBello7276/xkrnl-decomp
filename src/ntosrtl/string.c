#include "string.h"

#include "movemem.h"

// The table splits a code unit into an 8-bit page and two 4-bit indices.
// Block offsets in the upper and lower maps are measured in groups of four deltas.
typedef struct _NLS844_CASE_TABLE {
    UCHAR Page[256];
    UCHAR Upper[208];
    UCHAR Lower[208];
    USHORT Delta[992];
} NLS844_CASE_TABLE;

#include "case_table.h"

size_t wcslen(const WCHAR* str);
PVOID ExAllocatePoolWithTag(ULONG NumberOfBytes, ULONG Tag);
void ExFreePool(PVOID Block);

void RtlInitAnsiString(ANSI_STRING* Destination, const CHAR* Source) {
    Destination->Buffer = (CHAR*)Source;
    if (Source) {
        ULONG Length = 0;
        while (*Source) {
            Length++;
            Source++;
        }
        Destination->MaximumLength = (USHORT)(Length + 1);
        Destination->Length = (USHORT)Length;
    } else {
        Destination->Length = Destination->MaximumLength = 0;
    }
}

void RtlInitUnicodeString(UNICODE_STRING* Destination, const WCHAR* Source) {
    Destination->Buffer = (WCHAR*)Source;
    if (Source) {
        ULONG Length = 0;
        while ((USHORT)*Source) {
            Length += sizeof(WCHAR);
            Source++;
        }
        Destination->MaximumLength = (USHORT)(Length + sizeof(WCHAR));
        Destination->Length = (USHORT)Length;
    } else {
        Destination->Length = Destination->MaximumLength = 0;
    }
}

void RtlCopyString(STRING* Destination, const STRING* Source) {
    if (Source) {
        ULONG Length = Source->Length;
        CHAR* Dst = Destination->Buffer;
        const CHAR* Src = Source->Buffer;

        if ((USHORT)Length > Destination->MaximumLength) {
            Length = Destination->MaximumLength;
        }
        Destination->Length = (USHORT)Length;
        while (Length--) {
            *Dst++ = *Src++;
        }
    } else {
        Destination->Length = 0;
    }
}

static __forceinline ULONG RtlpUpcaseUnicodeChar(ULONG Ch) {
    if (Ch >= 'a') {
        if (Ch <= 'z') {
            Ch -= 'a' - 'A';
        } else {
            ULONG Page = Nls844UnicodeCaseTable.Page[(Ch >> 8) & 255];
            ULONG Block = Nls844UnicodeCaseTable.Upper[Page + ((Ch >> 4) & 15)];
            Ch = (USHORT)(Ch - Nls844UnicodeCaseTable.Delta[(Block << 2) + (Ch & 15)]);
        }
    }
    return Ch;
}

static __forceinline ULONG RtlpDowncaseUnicodeChar(ULONG Ch) {
    if (Ch >= 'A') {
        if (Ch <= 'Z') {
            Ch += 'a' - 'A';
        } else {
            ULONG Page = Nls844UnicodeCaseTable.Page[(Ch >> 8) & 255];
            ULONG Block = Nls844UnicodeCaseTable.Lower[Page + ((Ch >> 4) & 15)];
            Ch = (USHORT)(Ch + Nls844UnicodeCaseTable.Delta[(Block << 2) + (Ch & 15)]);
        }
    }
    return Ch;
}

ULONG RtlUpperChar(ULONG Ch) {
    ULONG Upper = RtlpUpcaseUnicodeChar((UCHAR)Ch);
    return Upper < 256 ? Upper : '?';
}

ULONG RtlLowerChar(ULONG Ch) {
    ULONG Lower = RtlpDowncaseUnicodeChar((UCHAR)Ch);
    return Lower < 256 ? Lower : '?';
}

ULONG RtlUpcaseUnicodeChar(ULONG Ch) {
    return RtlpUpcaseUnicodeChar(Ch);
}

ULONG RtlDowncaseUnicodeChar(ULONG Ch) {
    return RtlpDowncaseUnicodeChar(Ch);
}

LONG RtlCompareStringN(const CHAR* String1, LONG Length1, const CHAR* String2, LONG Length2,
                       ULONG CaseInsensitive) {
    const CHAR* End;
    ULONG Ch1, Ch2;

    if (Length1 == -1) {
        Length1 = strlen(String1);
    }
    if (Length2 == -1) {
        Length2 = strlen(String2);
    }
    End = String1 + ((ULONG)Length1 <= (ULONG)Length2 ? Length1 : Length2);
    if (CaseInsensitive) {
        while (String1 < End) {
            Ch1 = (UCHAR)*String1++;
            Ch2 = (UCHAR)*String2++;
            if (Ch1 != Ch2) {
                Ch1 = RtlUpperChar(Ch1);
                Ch2 = RtlUpperChar(Ch2);
                if (Ch1 != Ch2) {
                    return Ch1 - Ch2;
                }
            }
        }
    } else {
        while (String1 < End) {
            Ch1 = (UCHAR)*String1++;
            Ch2 = (UCHAR)*String2++;
            if (Ch1 != Ch2) {
                return Ch1 - Ch2;
            }
        }
    }
    return Length1 - Length2;
}

LONG RtlCompareString(const STRING* String1, const STRING* String2, ULONG CaseInsensitive) {
    return RtlCompareStringN(String1->Buffer, String1->Length, String2->Buffer, String2->Length,
                             CaseInsensitive);
}

LONG RtlCompareUnicodeStringN(const WCHAR* String1, LONG Length1, const WCHAR* String2, LONG Length2,
                              ULONG CaseInsensitive) {
    const WCHAR* End;
    ULONG Ch1, Ch2;

    if (Length1 == -1) {
        Length1 = wcslen(String1);
    }
    if (Length2 == -1) {
        Length2 = wcslen(String2);
    }
    End = String1 + ((ULONG)Length1 <= (ULONG)Length2 ? Length1 : Length2);
    if (CaseInsensitive) {
        while (String1 < End) {
            Ch1 = (USHORT)*String1++;
            Ch2 = (USHORT)*String2++;
            if (Ch1 != Ch2) {
                Ch1 = RtlUpcaseUnicodeChar(Ch1);
                Ch2 = RtlUpcaseUnicodeChar(Ch2);
                if (Ch1 != Ch2) {
                    return Ch1 - Ch2;
                }
            }
        }
    } else {
        while (String1 < End) {
            Ch1 = (USHORT)*String1++;
            Ch2 = (USHORT)*String2++;
            if (Ch1 != Ch2) {
                return Ch1 - Ch2;
            }
        }
    }
    return Length1 - Length2;
}

// The checked build reads each length again after the assertions.
static __forceinline void RtlpCheckUnicodeLength(const volatile UNICODE_STRING* String) {
    ASSERT(!(String->Length & 1));
}

LONG RtlCompareUnicodeString(const UNICODE_STRING* String1, const UNICODE_STRING* String2,
                             ULONG CaseInsensitive) {
    RtlpCheckUnicodeLength(String1);
    RtlpCheckUnicodeLength(String2);
    return RtlCompareUnicodeStringN(String1->Buffer, String1->Length / sizeof(WCHAR), String2->Buffer,
                                    String2->Length / sizeof(WCHAR), CaseInsensitive);
}

NTSTATUS RtlAppendStringToString(STRING* Destination, const STRING* Source) {
    USHORT Length = Source->Length;

    if (Length) {
        if (Destination->Length + Length > Destination->MaximumLength) {
            return STATUS_BUFFER_TOO_SMALL;
        }
        RtlMoveMemory(Destination->Buffer + Destination->Length, Source->Buffer, Length);
        Destination->Length += Length;
    }
    return STATUS_SUCCESS;
}

void RtlFreeAnsiString(ANSI_STRING* String) {
    if (String->Buffer) {
        ExFreePool(String->Buffer);
        memset(String, 0, sizeof(*String));
    }
}

void RtlCopyUnicodeString(UNICODE_STRING* Destination, const UNICODE_STRING* Source) {
    if (Source) {
        ULONG Length = Source->Length;
        WCHAR* Dst = Destination->Buffer;
        const WCHAR* Src = Source->Buffer;

        if ((USHORT)Length > Destination->MaximumLength) {
            Length = Destination->MaximumLength;
        }
        Destination->Length = (USHORT)Length;
        memcpy(Dst, Src, Length);
        if (Destination->Length < Destination->MaximumLength) {
            Dst[Length / sizeof(WCHAR)] = 0;
        }
    } else {
        Destination->Length = 0;
    }
}

NTSTATUS RtlAppendUnicodeToString(UNICODE_STRING* Destination, const WCHAR* Source) {
    if (Source) {
        const WCHAR* End = Source;
        ULONG Bytes = 0;
        USHORT Length;
        WCHAR* Dst;

        while ((USHORT)*End++) {
            Bytes += sizeof(WCHAR);
        }
        Length = (USHORT)Bytes;
        if (Destination->Length + Length > Destination->MaximumLength) {
            return STATUS_BUFFER_TOO_SMALL;
        }

        Dst = Destination->Buffer + Destination->Length / sizeof(WCHAR);
        RtlMoveMemory(Dst, (PVOID)Source, Length);
        Destination->Length += Length;
        if (Destination->Length < Destination->MaximumLength) {
            Dst[Length / sizeof(WCHAR)] = 0;
        }
    }
    return STATUS_SUCCESS;
}

NTSTATUS RtlAppendUnicodeStringToString(UNICODE_STRING* Destination, const UNICODE_STRING* Source) {
    USHORT Length = Source->Length;

    if (Length) {
        WCHAR* Dst;

        if (Destination->Length + Length > Destination->MaximumLength) {
            return STATUS_BUFFER_TOO_SMALL;
        }

        Dst = Destination->Buffer + Destination->Length / sizeof(WCHAR);
        RtlMoveMemory(Dst, Source->Buffer, Length);
        Destination->Length += Length;
        if (Destination->Length < Destination->MaximumLength) {
            Dst[Length / sizeof(WCHAR)] = 0;
        }
    }
    return STATUS_SUCCESS;
}

BOOLEAN RtlCreateUnicodeString(UNICODE_STRING* Destination, const WCHAR* Source) {
    ULONG Bytes = (wcslen(Source) + 1) * sizeof(WCHAR);

    Destination->Buffer = ExAllocatePoolWithTag(Bytes, 'grtS');
    if (Destination->Buffer) {
        RtlMoveMemory(Destination->Buffer, (PVOID)Source, Bytes);
        Destination->Length = (USHORT)(Bytes - sizeof(WCHAR));
        Destination->MaximumLength = (USHORT)Bytes;
        return TRUE;
    }
    return FALSE;
}

NTSTATUS RtlMultiByteToUnicodeN(WCHAR* Unicode, ULONG MaxBytes, ULONG* BytesWritten, const CHAR* MultiByte,
                               ULONG Bytes) {
    ULONG Count = MaxBytes / sizeof(WCHAR) < Bytes ? MaxBytes / sizeof(WCHAR) : Bytes;

    if (BytesWritten) {
        *BytesWritten = Count * sizeof(WCHAR);
    }

    while (Count--) {
        *Unicode++ = (UCHAR)*MultiByte++;
    }
    return STATUS_SUCCESS;
}

NTSTATUS RtlMultiByteToUnicodeSize(ULONG* UnicodeSize, const CHAR* MultiByte, ULONG Bytes) {
    *UnicodeSize = Bytes * sizeof(WCHAR);
    return STATUS_SUCCESS;
}

NTSTATUS RtlUnicodeToMultiByteSize(ULONG* MultiByteSize, const WCHAR* Unicode, ULONG Bytes) {
    *MultiByteSize = Bytes / sizeof(WCHAR);
    return STATUS_SUCCESS;
}

NTSTATUS RtlUnicodeToMultiByteN(CHAR* MultiByte, ULONG MaxBytes, ULONG* BytesWritten, const WCHAR* Unicode,
                               ULONG Bytes) {
    ULONG Count = Bytes / sizeof(WCHAR) < MaxBytes ? Bytes / sizeof(WCHAR) : MaxBytes;

    if (BytesWritten) {
        *BytesWritten = Count;
    }

    if (Count) {
        do {
            USHORT Ch = (USHORT)*Unicode;
            *MultiByte++ = (CHAR)(Ch < 256 ? Ch : '?');
            Unicode++;
        } while (--Count);
    }
    return STATUS_SUCCESS;
}

// This build handles either single-byte characters or 16-bit code units, one unit at a time.
LONG RtlCompareUtf8ToUnicode(const UCHAR* Utf8, ULONG Utf8Bytes, const UCHAR* String, ULONG Bytes,
                             ULONG Wide) {
    const UCHAR* End;
    ULONG Ch1, Ch2;
    ULONG Second, Third;
    LONG Difference;

    ASSERT(!Wide || !(Bytes & 1));
    End = Utf8 + Utf8Bytes;
    while (Utf8Bytes) {
        if (Wide) {
            if (Bytes < sizeof(WCHAR)) {
                return -1;
            }
            Ch2 = *(const USHORT*)String;
            Bytes -= sizeof(WCHAR);
            String += sizeof(WCHAR);
        } else {
            if (Bytes < 1) {
                return -1;
            }
            Ch2 = *String++;
            Bytes--;
        }

        Ch1 = *Utf8++;
        if (Ch1 >= 0x80) {
            // The original permits only two- and three-byte sequences here.
            if (Ch1 < 0xc0) {
                return -1;
            } else if (Ch1 < 0xe0) {
                if (Utf8Bytes < 2) {
                    return -1;
                }
                Second = *Utf8++ - 0x80;
                if (Second > 0x3f) {
                    return -1;
                }
                Ch1 = ((Ch1 & 0x1f) << 6) | (Second & 0x3f);
            } else {
                if (Ch1 >= 0xf0 || Utf8Bytes < 3) {
                    return -1;
                }
                Second = Utf8[0] - 0x80;
                Third = Utf8[1] - 0x80;
                Utf8 += 2;
                if (Second > 0x3f || Third > 0x3f) {
                    return -1;
                }
                Ch1 = ((Ch1 & 0xf) << 12) | ((Second & 0x3f) << 6) | (Third & 0x3f);
            }
        }
        if (Ch1 != Ch2) {
            Ch1 = RtlUpcaseUnicodeChar(Ch1);
            Ch2 = RtlUpcaseUnicodeChar(Ch2);
            Difference = Ch1 - Ch2;
            if (Difference) {
                return Difference;
            }
        }
        Utf8Bytes = End - Utf8;
    }
    return Bytes != 0;
}

ULONG RtlUnicodeToUtf8Size(const UCHAR* Src, ULONG Bytes, ULONG Wide) {
    const UCHAR* End;
    ULONG Size;
    ULONG Ch;

    ASSERT(!Wide || !(Bytes & 1));
    End = Src + Bytes;
    Size = 0;
    while (Src < End) {
        if (Wide) {
            Ch = *(const USHORT*)Src;
            Src += sizeof(WCHAR);
        } else {
            Ch = *Src++;
        }
        Size++;
        if (Ch >= 0x80) {
            if (Ch < 0x800) {
                Size++;
            } else {
                Size += 2;
            }
        }
    }
    return Size;
}

ULONG RtlUnicodeToUtf8(const UCHAR* Src, ULONG Bytes, ULONG Wide, UCHAR* Dst, ULONG Capacity) {
    const UCHAR* End;
    UCHAR* Start;
    UCHAR* Limit;
    ULONG Ch;
    ULONG Available;

    ASSERT(!Wide || !(Bytes & 1));
    End = Src + Bytes;
    Start = Dst;
    Limit = Dst + Capacity;
    while (Src < End) {
        if (Wide) {
            Ch = *(const USHORT*)Src;
            Src += sizeof(WCHAR);
        } else {
            Ch = *Src++;
        }
        Available = Limit - Dst;
        if (Ch < 0x80) {
            if (Available < 1) {
                break;
            }
            *Dst++ = (UCHAR)Ch;
        } else if (Ch < 0x800) {
            if (Available < 2) {
                break;
            }
            Dst[0] = (UCHAR)(0xc0 + ((Ch >> 6) & 0x1f));
            Dst[1] = (UCHAR)(0x80 + (Ch & 0x3f));
            Dst += 2;
        } else {
            if (Available < 3) {
                break;
            }
            Dst[0] = (UCHAR)(0xe0 + ((Ch >> 12) & 0xf));
            Dst[1] = (UCHAR)(0x80 + ((Ch >> 6) & 0x3f));
            Dst[2] = (UCHAR)(0x80 + (Ch & 0x3f));
            Dst += 3;
        }
    }
    return Dst - Start;
}

NTSTATUS RtlAnsiStringToUnicodeString(UNICODE_STRING* Destination, const ANSI_STRING* Source,
                                      ULONG AllocateDestination) {
    ULONG Size = (Source->Length + 1) * sizeof(WCHAR);
    ULONG BytesWritten;

    if (Size > 0xffff) {
        return STATUS_INVALID_PARAMETER_2;
    }
    Destination->Length = (USHORT)(Size - sizeof(WCHAR));
    if (AllocateDestination) {
        Destination->MaximumLength = (USHORT)Size;
        Destination->Buffer = ExAllocatePoolWithTag(Size, 'grtS');
        if (!Destination->Buffer) {
            return STATUS_NO_MEMORY;
        }
    } else if (Destination->Length >= Destination->MaximumLength) {
        return STATUS_BUFFER_OVERFLOW;
    }
    RtlMultiByteToUnicodeN(Destination->Buffer, Destination->Length, &BytesWritten, Source->Buffer,
                           Source->Length);
    Destination->Buffer[BytesWritten / sizeof(WCHAR)] = 0;
    return STATUS_SUCCESS;
}

NTSTATUS RtlUnicodeStringToAnsiString(ANSI_STRING* Destination, const UNICODE_STRING* Source,
                                      ULONG AllocateDestination) {
    NTSTATUS Status = STATUS_SUCCESS;
    ULONG Size = (Source->Length + sizeof(WCHAR)) / sizeof(WCHAR);
    ULONG BytesWritten;

    if (Size > 0xffff) {
        return STATUS_INVALID_PARAMETER_2;
    }
    Destination->Length = (USHORT)(Size - 1);
    if (AllocateDestination) {
        Destination->MaximumLength = (USHORT)Size;
        Destination->Buffer = ExAllocatePoolWithTag(Size, 'grtS');
        if (!Destination->Buffer) {
            return STATUS_NO_MEMORY;
        }
    } else if (Destination->Length >= Destination->MaximumLength) {
        if (!Destination->MaximumLength) {
            return STATUS_BUFFER_OVERFLOW;
        }
        Destination->Length = Destination->MaximumLength - 1;
        Status = STATUS_BUFFER_OVERFLOW;
    }
    RtlUnicodeToMultiByteN(Destination->Buffer, Destination->Length, &BytesWritten, Source->Buffer,
                           Source->Length);
    Destination->Buffer[BytesWritten] = 0;
    return Status;
}
