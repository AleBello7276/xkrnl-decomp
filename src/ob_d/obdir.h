#pragma once

#include <ob_d/ob.h>
#include <ob_d/obtable.h>

enum { OB_DIRECTORY_BUCKETS = 13 };
#define OB_WIN32_DEVICES_DIRECTORY ((HANDLE)-3)
#define OB_WIN32_OBJECTS_DIRECTORY ((HANDLE)-4)

typedef struct _OBJECT_HEADER_NAME_INFO {
    struct _OBJECT_HEADER_NAME_INFO* ChainLink;
    struct _OBJECT_DIRECTORY* Directory;
    ANSI_STRING Name;
} OBJECT_HEADER_NAME_INFO, *POBJECT_HEADER_NAME_INFO;

typedef struct _OBJECT_DIRECTORY {
    POBJECT_HEADER_NAME_INFO HashBuckets[OB_DIRECTORY_BUCKETS];
} OBJECT_DIRECTORY, *POBJECT_DIRECTORY;

typedef struct _OBJECT_DIRECTORY_INFORMATION {
    ANSI_STRING Name;
    ULONG Type;
} OBJECT_DIRECTORY_INFORMATION, *POBJECT_DIRECTORY_INFORMATION;

// The name record immediately precedes the standard header of a named object.
#define NAME_INFO_TO_HEADER(Info) ((POBJECT_HEADER)((Info) + 1))
#define NAME_INFO_TO_OBJECT(Info) ((PVOID)(NAME_INFO_TO_HEADER(Info) + 1))

extern const OBJECT_TYPE ObDirectoryObjectType;
extern POBJECT_DIRECTORY ObpRootDirectoryObject;
extern POBJECT_DIRECTORY ObpTitleWin32DevicesDirectoryObject;
extern POBJECT_DIRECTORY ObpSystemWin32DevicesDirectoryObject;
extern POBJECT_DIRECTORY ObpTitleWin32ObjectsDirectoryObject;
extern POBJECT_DIRECTORY ObpSystemWin32ObjectsDirectoryObject;

NTSTATUS NtCreateDirectoryObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes);
NTSTATUS NtOpenDirectoryObject(HANDLE* Handle, POBJECT_ATTRIBUTES ObjectAttributes);
NTSTATUS NtQueryDirectoryObject(HANDLE Handle, POBJECT_DIRECTORY_INFORMATION Buffer, ULONG Length,
                                BOOLEAN RestartScan, PULONG Context, PULONG ReturnLength);
ULONG ObpComputeHashIndex(PANSI_STRING Name);
bool ObpLookupElementNameInDirectory(POBJECT_DIRECTORY Directory, PANSI_STRING Name, ULONG ResolveLink,
                                     PVOID* Object);
void ObpDereferenceObjectHeaderNameInfoList(POBJECT_HEADER_NAME_INFO List);
void ObpDetachNonDirectoryObjects(POBJECT_DIRECTORY Directory);
void ObpDetachAllTitleNamedObjects(void);
