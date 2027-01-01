#pragma once

#include <ntosrtl/string.h>

typedef struct _DIRECTORY_ENUM_CONTEXT {
    ULONG FileIndex;
    UNICODE_STRING TemplateFileName;
} DIRECTORY_ENUM_CONTEXT, *PDIRECTORY_ENUM_CONTEXT;

bool IopCopyTemplateFileName(UNICODE_STRING* Destination, bool Utf8, const STRING* FileName);
NTSTATUS IoCreateDirectoryEnumContext(PVOID FileObject, const STRING* FileName, bool Utf8,
                                      PDIRECTORY_ENUM_CONTEXT* EnumContext);
bool IoIsNameInExpression(const UNICODE_STRING* Expression, const void* Name, ULONG NameLength, bool Unicode);
