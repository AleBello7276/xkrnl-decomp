#pragma once

#include <krnl.h>

int DmPrintHeader(char* Buffer, int Capacity, ULONG Mask, ULONG Print, ULONG Category,
                  const char* Path, int PathLength, int Line);
void DmPrintData(ULONG Print, ULONG Category, const char* Path, int PathLength, int Line,
                 const char* Format, ...);
