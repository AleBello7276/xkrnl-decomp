#include "ke_d/thredini.h"

// KiThreadStartup calls the routine saved in r20 with the values restored to r21 and r22.
typedef struct _KSWITCH_FRAME {
    UCHAR Reserved00[0x80];
    ULONGLONG SystemRoutine;
    ULONGLONG StartRoutine;
    ULONGLONG StartContext;
    UCHAR Reserved98[0x4C];
    void (*LinkRegister)(void);
    UCHAR ReservedE8[8];
} KSWITCH_FRAME, *PKSWITCH_FRAME;

void KiThreadStartup(void);

void KiInitializeContextThread(PKTHREAD Thread, PVOID SystemRoutine, PVOID StartRoutine, PVOID StartContext) {
    PKSWITCH_FRAME Frame;

    ASSERT(((ULONG_PTR)Thread & 15) == 0);
    Thread->MsrMask = 0xFDFFD7FF;
    Thread->Reserved17C = 0x10000;
    Frame = (PKSWITCH_FRAME)Thread->StackBase - 1;
    memset(Frame, 0, sizeof(*Frame));
    Frame->SystemRoutine = (ULONG_PTR)SystemRoutine;
    Frame->StartRoutine = (ULONG_PTR)StartRoutine;
    Frame->StartContext = (ULONG_PTR)StartContext;
    Frame->LinkRegister = KiThreadStartup;
    Thread->KernelStack = Frame;
}
