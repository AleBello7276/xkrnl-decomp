#include "imagedir.h"

#include <intrinsics.h>

PIMAGE_NT_HEADERS RtlImageNtHeader(PVOID Base) {
    PIMAGE_DOS_HEADER Dos = Base;
    PIMAGE_NT_HEADERS Nt = NULL;

    if (Dos && _byteswap_ushort(Dos->Magic) == 0x5A4D) {
        Nt = (PIMAGE_NT_HEADERS)((UCHAR*)Base + _byteswap_ulong(Dos->NewHeaderOffset));
        if (_byteswap_ulong(Nt->Signature) != 0x4550) {
            Nt = NULL;
        }
    }
    return Nt;
}

PIMAGE_SECTION_HEADER RtlSectionTableFromVirtualAddress(PIMAGE_NT_HEADERS Headers, PVOID Base, ULONG Rva) {
    ULONG Count = _byteswap_ushort(Headers->NumberOfSections);
    PIMAGE_SECTION_HEADER Section
        = (PIMAGE_SECTION_HEADER)((UCHAR*)&Headers->Magic + _byteswap_ushort(Headers->SizeOfOptionalHeader));
    ULONG Index;

    for (Index = 0; Index < Count; Index++, Section++) {
        ULONG Start = _byteswap_ulong(Section->VirtualAddress);
        ULONG Size = _byteswap_ulong(Section->SizeOfRawData);
        if (Rva >= Start && Rva < Start + Size) {
            return Section;
        }
    }
    return NULL;
}

PVOID RtlImageDirectoryEntryToData(PVOID Base, BOOLEAN MappedAsImage, USHORT Entry, PULONG Size) {
    PIMAGE_NT_HEADERS Headers;
    PIMAGE_SECTION_HEADER Section;
    ULONG Rva;

    if ((ULONG_PTR)Base & 1) {
        Base = (PVOID)((ULONG_PTR)Base & ~1UL);
        MappedAsImage = FALSE;
    }
    Headers = RtlImageNtHeader(Base);
    if (!Headers || _byteswap_ushort(Headers->Magic) != 0x10B
        || Entry >= _byteswap_ulong(Headers->NumberOfRvaAndSizes)) {
        return NULL;
    }
    Rva = _byteswap_ulong(Headers->DataDirectory[Entry].VirtualAddress);
    if (!Rva) {
        return NULL;
    }
    *Size = _byteswap_ulong(Headers->DataDirectory[Entry].Size);
    if (MappedAsImage || Rva < _byteswap_ulong(Headers->SizeOfHeaders)) {
        return (UCHAR*)Base + Rva;
    }
    Section = RtlSectionTableFromVirtualAddress(Headers, Base, Rva);
    if (Section) {
        // This build returns the offset within the section relative to Base.
        return (UCHAR*)Base + (Rva - _byteswap_ulong(Section->VirtualAddress));
    }
    return NULL;
}

PVOID RtlImageXexHeaderField(PXEX_HEADER Header, ULONG Key) {
    PXEX_HEADER_FIELD Fields = Header->Fields;
    UCHAR* End = (UCHAR*)Header + Header->SizeOfHeaders;
    UCHAR* Data = (UCHAR*)(Fields + Header->FieldCount);
    ULONG Low, High;

    if (Data <= (UCHAR*)Fields || Data > End) {
        return NULL;
    }

    Low = 0;
    High = Header->FieldCount;
    while (Low < High) {
        ULONG Mid = (High + Low) >> 1;
        if (Key < Fields[Mid].Key) {
            High = Mid;
        } else if (Key > Fields[Mid].Key) {
            Low = Mid + 1;
        } else {
            PXEX_HEADER_FIELD Field = &Fields[Mid];
            ULONG Words = Key & 0xFF;
            UCHAR* Value;
            ULONG Length;

            // Keys encode immediate values, inline words or offsets to a larger field.
            if (!Words) {
                return (PVOID)Field->Value;
            }
            if (Words == 1) {
                return &Field->Value;
            }
            Value = (UCHAR*)Header + Field->Value;
            if (Value < Data || Value >= End) {
                return NULL;
            }
            if (Words == 0xFF) {
                if (Value + sizeof(ULONG) > End) {
                    return NULL;
                }
                Length = *(PULONG)Value;
            } else {
                Length = Words * sizeof(ULONG);
            }
            if (Value + Length < Value || Value + Length > End) {
                return NULL;
            }
            return Value;
        }
    }
    return NULL;
}

PANSI_STRING RtlImageXexHeaderString(PXEX_HEADER Header, ULONG Key, PANSI_STRING String) {
    PULONG Field = RtlImageXexHeaderField(Header, Key);
    PCHAR Buffer;

    if (!Field) {
        return NULL;
    }
    Buffer = (PCHAR)(Field + 1);
    String->Buffer = Buffer;
    String->Length = 0;
    // The original checks the fixed buffer start while advancing only Length.
    while (((UCHAR*)String->Buffer)[String->Length]) {
        if (Buffer >= (PCHAR)Field + *Field) {
            return NULL;
        }
        ++String->Length;
    }
    String->MaximumLength = (USHORT)((PCHAR)Field + *Field - Buffer);
    return String;
}
