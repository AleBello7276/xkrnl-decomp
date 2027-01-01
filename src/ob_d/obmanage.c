#include "ob_d/obmanage.h"
#include "ob_d/obhandle.h"

typedef struct _EX_TITLE_TERMINATE_REGISTRATION {
    void (*NotificationRoutine)(void);
    UCHAR Priority;
    LIST_ENTRY ListEntry;
} EX_TITLE_TERMINATE_REGISTRATION;

void ExRegisterTitleTerminateNotification(EX_TITLE_TERMINATE_REGISTRATION* Registration, BOOLEAN Register);
void KeBugCheck(ULONG Code);

enum {
    OB_PERMANENT_DIRECTORY_ATTRIBUTES = OBJ_SYSTEM | OBJ_PERMANENT,
    OBJECT_INITIALIZATION_FAILED = 0x5E
};

#define OB_DIRECTORY_NAME(Symbol, Literal)                                                                    \
    const CHAR Symbol##Buffer[] = Literal;                                                                   \
    const ANSI_STRING Symbol = {sizeof(Symbol##Buffer) - 1, sizeof(Symbol##Buffer), (PCHAR)Symbol##Buffer}

OB_DIRECTORY_NAME(ObpIoDevicesString, "\\Device");
OB_DIRECTORY_NAME(ObpTitleWin32DevicesString, "\\??");
OB_DIRECTORY_NAME(ObpTitleWin32ObjectsString, "\\TitleNamedObjects");
OB_DIRECTORY_NAME(ObpSystemWin32DevicesString, "\\System??");
OB_DIRECTORY_NAME(ObpSystemWin32ObjectsString, "\\SystemNamedObjects");

EX_TITLE_TERMINATE_REGISTRATION ObpTitleTerminateRegistration = {ObpTitleTerminateNotification, 110};

// Object types without a wait target use this initially signaled event.
KEVENT ObDefaultObject = {
    {SynchronizationEvent, 0, {0}, 0, 1,
     {&ObDefaultObject.Header.WaitListHead, &ObDefaultObject.Header.WaitListHead}}
};

void ObpTitleTerminateNotification(void) {
    ObpCloseAllTitleHandles();
    ObpDetachAllTitleNamedObjects();
    ObpDetachNonDirectoryObjects(ObpTitleWin32DevicesDirectoryObject);
    ObpDetachNonDirectoryObjects(ObpTitleWin32ObjectsDirectoryObject);
}

void ObDissectName(ANSI_STRING Name, PANSI_STRING FirstName, PANSI_STRING RemainingName) {
    ULONG Start;
    ULONG Index;

    FirstName->MaximumLength = FirstName->Length = 0;
    FirstName->Buffer = NULL;
    RemainingName->MaximumLength = RemainingName->Length = 0;
    RemainingName->Buffer = NULL;
    if (Name.Length == 0) {
        return;
    }
    // Return views into the original string, skipping a single leading separator.
    Index = 0;
    if (Name.Buffer[0] == '\\') {
        Index++;
    }
    Start = Index;
    for (; Index < Name.Length; Index++) {
        if (Name.Buffer[Index] == '\\') {
            break;
        }
    }
    FirstName->Buffer = Name.Buffer + Start;
    FirstName->MaximumLength = FirstName->Length = (USHORT)(Index - Start);
    if (Index < Name.Length) {
        RemainingName->Buffer = Name.Buffer + Index + 1;
        RemainingName->MaximumLength = RemainingName->Length = (USHORT)(Name.Length - Index - 1);
    }
}

bool ObpCreatePermanentDirectoryObject(const ANSI_STRING* Name, POBJECT_DIRECTORY* Directory) {
    OBJECT_ATTRIBUTES Attributes;
    HANDLE Handle;
    NTSTATUS Status;

    Attributes.RootDirectory = NULL;
    Attributes.Attributes = OB_PERMANENT_DIRECTORY_ATTRIBUTES;
    Attributes.ObjectName = (PANSI_STRING)Name;
    Status = NtCreateDirectoryObject(&Handle, &Attributes);
    if (!NT_SUCCESS(Status)) {
        return FALSE;
    }
    Status = ObReferenceObjectByHandle(Handle, &ObDirectoryObjectType, (PVOID*)Directory);
    if (!NT_SUCCESS(Status)) {
        return FALSE;
    }
    NtClose(Handle);
    return TRUE;
}

void ObInitializeSystem(void) {
    ObpInitializeObjectHandleTable(&ObTitleObjectHandleTable, OB_TITLE_PROCESS, 0xF8, FALSE);
    ObpInitializeObjectHandleTable(&ObSystemObjectHandleTable, OB_SYSTEM_PROCESS, 0xFA, FALSE);
    ObpInitializeObjectHandleTable(&ObTitleThreadIdHandleTable, OB_TITLE_PROCESS, 0xF9, FALSE);
    ObpInitializeObjectHandleTable(&ObSystemThreadIdHandleTable, OB_SYSTEM_PROCESS, 0xFB, FALSE);
    ExRegisterTitleTerminateNotification(&ObpTitleTerminateRegistration, TRUE);

    if (!ObpCreatePermanentDirectoryObject(NULL, &ObpRootDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
    if (!ObpCreatePermanentDirectoryObject(&ObpIoDevicesString, &ObpIoDevicesDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
    if (!ObpCreatePermanentDirectoryObject(&ObpTitleWin32DevicesString,
                                           &ObpTitleWin32DevicesDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
    if (!ObpCreatePermanentDirectoryObject(&ObpTitleWin32ObjectsString,
                                           &ObpTitleWin32ObjectsDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
    if (!ObpCreatePermanentDirectoryObject(&ObpSystemWin32DevicesString,
                                           &ObpSystemWin32DevicesDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
    if (!ObpCreatePermanentDirectoryObject(&ObpSystemWin32ObjectsString,
                                           &ObpSystemWin32ObjectsDirectoryObject)) {
        KeBugCheck(OBJECT_INITIALIZATION_FAILED);
    }
}
