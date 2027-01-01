// Offsets used by the 21256.18_D PowerPC code. Compile with the target compiler.
#include "layout.h"

#include <ke_d/apcobj.h>
#include <ke_d/apcsup.h>
#include <ke_d/clockint.h>
#include <ke_d/devquobj.h>
#include <ke_d/dpcobj.h>
#include <ke_d/dpcsup.h>
#include <ke_d/eventobj.h>
#include <ke_d/intobj.h>
#include <ke_d/ipi.h>
#include <ke_d/miscc.h>
#include <ke_d/mutntobj.h>
#include <ke_d/procobj.h>
#include <ke_d/queueobj.h>
#include <ke_d/semphobj.h>
#include <ke_d/thredini.h>
#include <ke_d/thredobj.h>
#include <ke_d/thredsup.h>
#include <ke_d/timerobj.h>
#include <ke_d/tls.h>
#include <ke_d/wait.h>
#include <ke_d/waitsup.h>
#include <ke_d/xipi.h>
#include <ke_d/yield.h>
#include <mmx_d/virtual.h>

WIDTH(DISPATCHER_HEADER, 0x10);

WIDTH(KAPC, 0x28);

WIDTH(KDPC, 0x1c);
OFFSET(KDPC, Inserted, 0x2);
OFFSET(KDPC, Number, 0x3);
OFFSET(KDPC, DeferredRoutine, 0xc);

WIDTH(KEVENT, 0x10);

WIDTH(KINTERRUPT, 0x14);

OFFSET(KPCR, DispatchInterruptPending, 0x8);
OFFSET(KPCR, ApcInterruptPending, 0x9);
OFFSET(KPCR, TimerRequest, 0xe);
OFFSET(KPCR, m_currentIrql, 0x18);
OFFSET(KPCR, BackgroundScheduling, 0x19);
OFFSET(KPCR, StartBackgroundScheduling, 0x1a);
OFFSET(KPCR, StopBackgroundScheduling, 0x1b);
OFFSET(KPCR, TimerHand, 0x1c);
OFFSET(KPCR, CurrentDpcRoutine, 0x68);
OFFSET(KPCR, m_stackPtr, 0x70);
OFFSET(KPCR, InterruptRoutine, 0x80);
OFFSET(KPCR, CurrentThread, 0x100);
OFFSET(KPCR, Prcb, 0x100);
OFFSET(KPCR, m_ProcessorNum, 0x10c);

OFFSET(KPRCB, SetMember, 0x10);
OFFSET(KPRCB, DpcTime, 0x14);
OFFSET(KPRCB, InterruptTime, 0x18);
OFFSET(KPRCB, CurrentPacket, 0x24);
OFFSET(KPRCB, TargetSet, 0x30);
OFFSET(KPRCB, WorkerRoutine, 0x34);
OFFSET(KPRCB, SignalDone, 0x38);
OFFSET(KPRCB, RequestSummary, 0x3c);
OFFSET(KPRCB, DpcInterruptRequested, 0x40);
OFFSET(KPRCB, DpcLock, 0x44);
OFFSET(KPRCB, DpcListHead, 0x48);
OFFSET(KPRCB, DpcRoutineActive, 0x50);
OFFSET(KPRCB, PrcbLock, 0x54);
OFFSET(KPRCB, DispatcherReadyListHead, 0x68);
OFFSET(KPRCB, ThreadReaperDpc, 0x168);
OFFSET(KPRCB, SwitchProcessorDpc, 0x18c);

WIDTH(KPROCESS, 0x60);
OFFSET(KPROCESS, ThreadListHead, 0x4);
OFFSET(KPROCESS, ThreadQuantum, 0xc);
OFFSET(KPROCESS, DefaultKernelStackSize, 0x1c);
OFFSET(KPROCESS, ProcessType, 0x2f);
OFFSET(KPROCESS, TlsSlotBitmap, 0x30);

WIDTH(KSEMAPHORE, 0x14);

WIDTH(KTHREAD, 0xab0);
OFFSET(KTHREAD, Timer, 0x18);
OFFSET(KTHREAD, TimerWaitBlock, 0x40);
OFFSET(KTHREAD, KernelTime, 0x58);
OFFSET(KTHREAD, TlsData, 0x68);
OFFSET(KTHREAD, State, 0x6c);
OFFSET(KTHREAD, Alerted, 0x6d);
OFFSET(KTHREAD, Priority, 0x70);
OFFSET(KTHREAD, ApcListHead, 0x74);
OFFSET(KTHREAD, Process, 0x84);
OFFSET(KTHREAD, KernelApcInProgress, 0x88);
OFFSET(KTHREAD, ApcQueueLock, 0x8c);
OFFSET(KTHREAD, WaitStatus, 0xa0);
OFFSET(KTHREAD, WaitNext, 0xa6);
OFFSET(KTHREAD, WaitBlockList, 0xa8);
OFFSET(KTHREAD, KernelApcDisable, 0xb0);
OFFSET(KTHREAD, Quantum, 0xb4);
OFFSET(KTHREAD, BasePriority, 0xb9);
OFFSET(KTHREAD, PriorityDecrement, 0xba);
OFFSET(KTHREAD, SuspendCount, 0xbc);
OFFSET(KTHREAD, Preempted, 0xbd);
OFFSET(KTHREAD, CurrentPrcb, 0xc0);
OFFSET(KTHREAD, MaximumPriority, 0xca);
OFFSET(KTHREAD, ActiveTimerListLock, 0xcc);
OFFSET(KTHREAD, SuspendApc, 0xd4);
OFFSET(KTHREAD, SuspendSemaphore, 0xfc);
OFFSET(KTHREAD, ThreadListEntry, 0x110);
OFFSET(KTHREAD, Queue, 0x118);
OFFSET(KTHREAD, QueueListEntry, 0x11c);
OFFSET(KTHREAD, ActiveTimerListHead, 0x144);
OFFSET(KTHREAD, ThreadId, 0x14c);
OFFSET(KTHREAD, IrpList, 0x154);
OFFSET(KTHREAD, TerminateApc, 0xa88);
OFFSET(KTHREAD, TlsSlots, 0xab0);

WIDTH(KTIMER, 0x28);

WIDTH(KWAIT_BLOCK, 0x18);

OFFSET(MM_ADDRESS_SPACE, mTreeA, 0x70);
OFFSET(MM_ADDRESS_SPACE, mTreeB, 0x8c);
