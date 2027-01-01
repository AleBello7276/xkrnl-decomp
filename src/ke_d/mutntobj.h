#pragma once

#include "ke_d/dispatcher.h"

typedef struct _KMUTANT {
    DISPATCHER_HEADER Header;
    LIST_ENTRY MutantListEntry;
    PKTHREAD OwnerThread;
    BOOLEAN Abandoned;
} KMUTANT, *PKMUTANT;

void KeInitializeMutant(PKMUTANT Mutant, BOOLEAN InitialOwner);
LONG KeReleaseMutant(PKMUTANT Mutant, LONG Increment, BOOLEAN Abandoned, BOOLEAN Wait);
