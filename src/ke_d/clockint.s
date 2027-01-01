option dotname
include pcr.s
include ppc.inc

extern KdPollBreakIn:near
extern DbgBreakPointWithStatus:near
extern KeTimeStampBundle:byte
extern KiTimerTableListHead:byte

DISPATCH_LEVEL equ 2
IPI_CLOCK_LEVEL equ 70h
CLOCK_LEVEL equ 74h
ClockIncrement equ 10000
ClockQuantumDecrement equ 3

; Interrupt controller and timer registers.
InterruptWindowHigh equ 7FFFh
InterruptPriority equ 8
SendIpi equ 10h
EndOfInterrupt equ 68h
OtherProcessors equ 3Eh
TimerWindowHigh equ 7FEAh
TimerAcknowledge equ 106Ch

; Offsets relative to the PCR and to the current thread, respectively.
PcrDpcTime equ 114h
PcrInterruptTime equ 118h
PcrDpcRoutineActive equ 150h
PcrIdleThread equ 300h
ThreadKernelTime equ 58h
ThreadQuantum equ 0B4h

; TIMESTAMP_BUNDLE and the offset from KTIMER.TimerListEntry to DueTime.
InterruptTime equ 0
SystemTime equ 8
TickCount equ 10h
TimerDueTime equ -8

FrameSize equ 60h
SavedTrapFrame equ 8

ClockPrologue macro
    std r31, -8(r1)
    mflr r31
    std r30, -16(r1)
    stwu r1, -FrameSize(r1)
endm

; Save the interrupted IRQL, then allow higher-priority interrupts.
EnterClockLevel macro
    mr r30, r4
    li r6, CLOCK_LEVEL
    stb r6, KPCR.m_currentIrql(r13)
    std r6, InterruptPriority(r5)
    eieio
    ld r6, InterruptPriority(r5)
    li r7, -8000h
    SetMsrLimited 7
endm

LoadThreads macro
    addi r11, r13, PcrIdleThread
    lwz r12, KPCR.CurrentThread(r13)
endm

.code

KiClockInterrupt proc
    ClockPrologue
ClockPrologueEnd::
    stw r3, SavedTrapFrame(r1)
    EnterClockLevel

    ; Acknowledge the timer and broadcast the tick to processors 1 through 5.
    lis r8, TimerWindowHigh
    lis r9, 100h
    stw r9, TimerAcknowledge(r8)
    eieio
    li r4, OtherProcessors
    rldicr r4, r4, 16, 47
    addi r4, r4, IPI_CLOCK_LEVEL
    std r4, SendIpi(r5)
    eieio
    bl KdPollBreakIn
    cmplwi r3, 0
    bc 15, 2, UpdateTime
    li r3, 1
    bl DbgBreakPointWithStatus

UpdateTime:
    lis r6, offset KeTimeStampBundle
    addi r6, r6, offset KeTimeStampBundle
    ld r7, InterruptTime(r6)
    ld r9, SystemTime(r6)
    lwz r5, TickCount(r6)
    lis r3, offset KiTimerTableListHead
    addi r3, r3, offset KiTimerTableListHead
    LoadThreads
    addi r7, r7, ClockIncrement
    addi r9, r9, ClockIncrement

    ; Index the 32 eight-byte list heads with the previous tick count.
    rlwinm r4, r5, 3, 24, 28
    add r3, r3, r4
    lwz r4, 0(r3)
    addi r10, r5, 1
    std r7, InterruptTime(r6)
    std r9, SystemTime(r6)
    stw r10, TickCount(r6)
    cmplw r3, r4
    bc 15, 2, UpdateRunTime
    ld r8, TimerDueTime(r4)
    cmpld r7, r8
    bc 15, 0, UpdateRunTime

    ; Leave the starting tick intact when a timer request is already pending.
    lbz r6, KPCR.TimerRequest(r13)
    li r10, DISPATCH_LEVEL
    cmplwi r6, 0
    bc 6, 2, UpdateRunTime
    stb r10, KPCR.TimerRequest(r13)
    stw r5, KPCR.TimerHand(r13)
    stb r10, KPCR.DispatchInterruptPending(r13)

UpdateRunTime::
    ; Both vectors inherit CR2.EQ from the external interrupt dispatcher.
    lwz r7, ThreadQuantum(r12)
    cmplw cr7, r11, r12
    bc 6, 10, ChargeInterrupt
ChargeThread:
    lwz r8, ThreadKernelTime(r12)
    addi r8, r8, 1
    stw r8, ThreadKernelTime(r12)
UpdateQuantum:
    bc 14, 30, ExitClock
    subi r7, r7, ClockQuantumDecrement
    stw r7, ThreadQuantum(r12)
    cmpwi r7, 0
    bc 15, 1, ExitClock
    li r10, DISPATCH_LEVEL
    stb r10, KPCR.QuantumEnd(r13)
    stb r10, KPCR.DispatchInterruptPending(r13)

ExitClock:
    li r0, 0
    SetMsrLimited 0
    lis r5, InterruptWindowHigh
    rlwimi r5, r13, 0, 16, 31
    stb r30, KPCR.m_currentIrql(r13)
    std r30, EndOfInterrupt(r5)
    eieio
    ld r30, InterruptPriority(r5)
    lwz r3, SavedTrapFrame(r1)
    mtlr r31
    ld r30, FrameSize - 16(r1)
    ld r31, FrameSize - 8(r1)
    addi r1, r1, FrameSize
    blr

ChargeInterrupt:
    cmplwi r30, DISPATCH_LEVEL
    bc 6, 2, ChargeIsr
    bc 6, 30, ChargeDpc
    lwz r9, PcrDpcRoutineActive(r13)
    cmplwi r9, 0
    bc 14, 2, ChargeThread
ChargeDpc:
    lwz r8, PcrDpcTime(r13)
    addi r8, r8, 1
    stw r8, PcrDpcTime(r13)
    b UpdateQuantum
ChargeIsr:
    lwz r8, PcrInterruptTime(r13)
    addi r8, r8, 1
    stw r8, PcrInterruptTime(r13)
    b UpdateQuantum
ClockEnd::
KiClockInterrupt endp

; Secondary processors only charge runtime and service their own quantum.
KiIpiClockInterrupt proc
    ClockPrologue
IpiPrologueEnd::
    stw r3, SavedTrapFrame(r1)
    LoadThreads
    EnterClockLevel
    b UpdateRunTime
IpiEnd::
KiIpiClockInterrupt endp

UnwindInfo macro Routine, PrologueEnd, RoutineEnd
    dd offset Routine
    dd 40000000h or (((RoutineEnd - Routine) / 4) shl 8) or ((PrologueEnd - Routine) / 4)
endm

.pdata segment read
    UnwindInfo KiClockInterrupt, ClockPrologueEnd, ClockEnd
    UnwindInfo KiIpiClockInterrupt, IpiPrologueEnd, IpiEnd
.pdata ends

end
