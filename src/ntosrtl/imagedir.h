#pragma once

#include <krnl.h>

// Only the fields used by the directory routines are named. PE fields are little endian.
typedef struct _IMAGE_DOS_HEADER {
    USHORT Magic;
    UCHAR Reserved02[0x3A];
    ULONG NewHeaderOffset;
} IMAGE_DOS_HEADER, *PIMAGE_DOS_HEADER;

typedef struct _IMAGE_DATA_DIRECTORY {
    ULONG VirtualAddress;
    ULONG Size;
} IMAGE_DATA_DIRECTORY;

typedef struct _IMAGE_NT_HEADERS {
    ULONG Signature;
    USHORT Machine;
    USHORT NumberOfSections;
    UCHAR Reserved08[12];
    USHORT SizeOfOptionalHeader;
    USHORT Characteristics;
    USHORT Magic;
    UCHAR Reserved1A[0x36];
    ULONG SizeOfImage;
    ULONG SizeOfHeaders;
    ULONG CheckSum;
    UCHAR Reserved5C[0x18];
    ULONG NumberOfRvaAndSizes;
    IMAGE_DATA_DIRECTORY DataDirectory[16];
} IMAGE_NT_HEADERS, *PIMAGE_NT_HEADERS;

typedef struct _IMAGE_SECTION_HEADER {
    UCHAR Name[8];
    ULONG VirtualSize;
    ULONG VirtualAddress;
    ULONG SizeOfRawData;
    ULONG PointerToRawData;
    UCHAR Reserved18[0x10];
} IMAGE_SECTION_HEADER, *PIMAGE_SECTION_HEADER;

typedef struct _XEX_HEADER_FIELD {
    ULONG Key;
    ULONG Value;
} XEX_HEADER_FIELD, *PXEX_HEADER_FIELD;

typedef struct _XEX_HEADER {
    ULONG Signature;
    ULONG ModuleFlags;
    ULONG SizeOfHeaders;
    UCHAR Reserved0C[8];
    ULONG FieldCount;
    XEX_HEADER_FIELD Fields[];
} XEX_HEADER, *PXEX_HEADER;

PIMAGE_NT_HEADERS RtlImageNtHeader(PVOID Base);
PIMAGE_SECTION_HEADER RtlSectionTableFromVirtualAddress(PIMAGE_NT_HEADERS Headers, PVOID Base, ULONG Rva);
PVOID RtlImageDirectoryEntryToData(PVOID Base, BOOLEAN MappedAsImage, USHORT Entry, PULONG Size);
PVOID RtlImageXexHeaderField(PXEX_HEADER Header, ULONG Key);
PANSI_STRING RtlImageXexHeaderString(PXEX_HEADER Header, ULONG Key, PANSI_STRING String);
