#pragma once

#include <ke_d/eventobj.h>
#include <ob_d/obdir.h>

extern KEVENT ObDefaultObject;
extern POBJECT_DIRECTORY ObpIoDevicesDirectoryObject;

void ObpTitleTerminateNotification(void);
void ObDissectName(ANSI_STRING Name, PANSI_STRING FirstName, PANSI_STRING RemainingName);
bool ObpCreatePermanentDirectoryObject(const ANSI_STRING* Name, POBJECT_DIRECTORY* Directory);
void ObInitializeSystem(void);
