#include "fsrtl.h"

#include <ex_d/pool.h>
#include <ob_d/ob.h>

bool IopCopyTemplateFileName(UNICODE_STRING* Destination, bool Utf8, const STRING* FileName) {
    const UCHAR* Source = (const UCHAR*)FileName->Buffer;
    const UCHAR* End = Source + FileName->Length;
    WCHAR* Start = Destination->Buffer;
    WCHAR* Output = Start;
    bool AfterStar = FALSE;

    while (Source < End) {
        ULONG Character = *Source++;

        if (Utf8 && Character >= 0x80) {
            ULONG Second, Third;

            if (Character < 0xC0) {
                return FALSE;
            }
            if (Character < 0xE0) {
                if (End - Source < 1) {
                    return FALSE;
                }
                Second = *Source++ - 0x80;
                if (Second > 0x3F) {
                    return FALSE;
                }
                Character = ((Character & 0x1F) << 6) | (Second & 0x3F);
            } else {
                if (Character >= 0xF0 || End - Source < 2) {
                    return FALSE;
                }
                Second = Source[0] - 0x80;
                Third = Source[1] - 0x80;
                Source += 2;
                if (Second > 0x3F || Third > 0x3F) {
                    return FALSE;
                }
                Character = ((Character & 0x0F) << 12) | ((Second & 0x3F) << 6) | (Third & 0x3F);
            }
        }

        // A '*' can only end the pattern or precede a dot.
        if (AfterStar) {
            if (Character != '.') {
                return FALSE;
            }
            AfterStar = FALSE;
        }
        if (Character == '*') {
            AfterStar = TRUE;
        } else {
            Character = RtlUpcaseUnicodeChar(Character);
        }
        *Output++ = (WCHAR)Character;
    }
    Destination->Length = (USHORT)((UCHAR*)Output - (UCHAR*)Start);
    assert(Destination->Length <= Destination->MaximumLength);
    return TRUE;
}

NTSTATUS IoCreateDirectoryEnumContext(PVOID FileObject, const STRING* FileName, bool Utf8,
                                      PDIRECTORY_ENUM_CONTEXT* EnumContext) {
    PDIRECTORY_ENUM_CONTEXT Context;
    ULONG Length;

    // An empty template or a lone '*' matches every entry.
    if (FileName && FileName->Length && !(FileName->Length == 1 && FileName->Buffer[0] == '*')) {
        Length = FileName->Length * sizeof(WCHAR);
    } else {
        Length = 0;
    }
    Context = ExAllocatePoolTypeWithTag(sizeof(*Context) + Length, 'eDoI',
                                        ObIsTitleObject(FileObject) ? 1 : 2);
    if (!Context) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }
    memset(Context, 0, sizeof(*Context));
    if (Length) {
        Context->TemplateFileName.MaximumLength = (USHORT)Length;
        Context->TemplateFileName.Buffer = (WCHAR*)(Context + 1);
        if (!IopCopyTemplateFileName(&Context->TemplateFileName, Utf8, FileName)) {
            ExFreePool(Context);
            return STATUS_INVALID_PARAMETER;
        }
    }
    *EnumContext = Context;
    return STATUS_SUCCESS;
}

bool IoIsNameInExpression(const UNICODE_STRING* Expression, const void* Name, ULONG NameLength, bool Unicode) {
    const WCHAR* Pattern;
    const WCHAR* PatternEnd;
    const UCHAR* Current;
    const UCHAR* End;

    assert(Expression->Length != 0);
    assert(!Unicode || !(NameLength & 1));
    if (!NameLength) {
        return FALSE;
    }

    Pattern = Expression->Buffer;
    Current = Name;
    End = Current + NameLength;
    PatternEnd = (const WCHAR*)((const UCHAR*)Pattern + Expression->Length);
    while (Pattern < PatternEnd) {
        ULONG Match = (USHORT)*Pattern++;
        ULONG Character;

        if (Match == '*') {
            if (Pattern == PatternEnd) {
                return TRUE;
            }
            assert(*Pattern == '.');
            Pattern++;
            // Consume through the first dot, or up to the end of the name.
            if (Unicode) {
                const WCHAR* Wide = (const WCHAR*)Current;
                while (Wide != (const WCHAR*)End && *Wide++ != '.') {
                }
                Current = (const UCHAR*)Wide;
            } else {
                while (Current != End && *Current++ != '.') {
                }
            }
        } else {
            if (Current == End) {
                return FALSE;
            }
            if (Unicode) {
                Character = *(const USHORT*)Current;
                Current += sizeof(WCHAR);
            } else {
                Character = *Current++;
            }
            if (Match != '?' && Character != Match && RtlUpcaseUnicodeChar(Character) != Match) {
                return FALSE;
            }
        }
    }
    return Current == End;
}
