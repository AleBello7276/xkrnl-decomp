option dotname
include pcr.s
include ppc.inc

extern KiProcessorBlock:dword
extern KdFreezeTargetExecution:near
extern DumpProcessorDumpState:near

IPI_LEVEL equ 78h
IPI_APC equ 1
IPI_DISPATCH equ 2
IPI_FREEZE equ 4
IPI_DUMP_STATE equ 10h
IPI_START_BACKGROUND equ 20h

; Offsets from the processor control block embedded in the PCR.
PrcbBase equ KPCR.CurrentThread
SetMember equ 10h
CurrentPacket equ 24h
TargetSet equ 30h
WorkerRoutine equ 34h
SignalDone equ 38h
RequestSummary equ 3Ch

; Trap entry saved the volatile registers. Save r14-r28 directly and take
; the interrupted values of r29-r31 from the handler's own stack frame.
CallWithTrapFrame macro Handler
    local Slot
    lwz r3, 8(r1)
    ld r4, 50h(r1)
    ld r5, 58h(r1)
    ld r6, 60h(r1)
    for Reg, <14,15,16,17,18,19,20,21,22,23,24,25,26,27,28>
        Slot = 50h + (Reg * 8)
        std r&Reg, Slot(r3)
    endm
    std r4, 138h(r3)
    std r5, 140h(r3)
    std r6, 148h(r3)
    bl Handler
    lwz r3, 8(r1)
    for Reg, <14,15,16,17,18,19,20,21,22,23,24,25,26,27,28>
        Slot = 50h + (Reg * 8)
        ld r&Reg, Slot(r3)
    endm
    ld r4, 138h(r3)
    ld r5, 140h(r3)
    ld r6, 148h(r3)
    std r4, 50h(r1)
    std r5, 58h(r1)
    std r6, 60h(r1)
endm

.code

; Walk the target mask. Merge the request bits atomically on each processor.
KiIpiSend proc
    mr r5, r3
    lis r6, offset KiProcessorBlock
    addi r6, r6, offset KiProcessorBlock
    li r7, RequestSummary
Scan:
    clrlwi r8, r3, 31
    cmplwi r8, 0
    bc 15, 2, Advance
    lwz r9, 0(r6)
Merge:
    mfmsr r11
    SetMsrLimited 13
    lwarx r10, r7, r9
    or r10, r10, r4
    stwcx. r10, r7, r9
    SetMsrLimited 11
    bc 6, 2, Merge
Advance:
    srwi r3, r3, 1
    cmplwi r3, 0
    addi r6, r6, 4
    bc 7, 2, Scan
KiIpiSend endp

; Shared tail of both send paths. r5 still holds the original target mask.
KiRequestIpi proc
    lis r11, 7FFFh
    rlwimi r11, r13, 0, 16, 31
    rldicr r5, r5, 16, 47
    addi r5, r5, IPI_LEVEL
    std r5, 10h(r11)
    eieio
    blr
KiRequestIpi endp

KiIpiSendPacket proc
    addi r10, r13, PrcbBase
    stw r3, PrcbBase + TargetSet(r13)
    stw r4, PrcbBase + WorkerRoutine(r13)
    stw r5, PrcbBase + CurrentPacket(r13)
    stw r6, PrcbBase + CurrentPacket + 4(r13)
    stw r7, PrcbBase + CurrentPacket + 8(r13)
    ; Publish the packet before any target can observe the sender.
    sync
    mr r5, r3
    lis r6, offset KiProcessorBlock
    addi r6, r6, offset KiProcessorBlock
    li r7, SignalDone
ScanPacket:
    clrlwi r8, r3, 31
    cmplwi r8, 0
    bc 15, 2, NextPacket
    lwz r9, 0(r6)
Claim:
    mfmsr r11
    SetMsrLimited 13
    lwarx r0, r7, r9
    cmplwi r0, 0
    bc 6, 2, Busy
    stwcx. r10, r7, r9
    SetMsrLimited 11
    bc 6, 2, WaitForSlot
NextPacket:
    srwi r3, r3, 1
    cmplwi r3, 0
    addi r6, r6, 4
    bc 7, 2, ScanPacket
    b KiRequestIpi
Busy:
    stwcx. r0, r7, r9
    SetMsrLimited 11
WaitForSlot:
    lwzx r0, r7, r9
    cmplwi r0, 0
    bc 15, 2, Claim
    b WaitForSlot
KiIpiSendPacket endp

KiIpiSignalPacketDone proc
    lwz r4, PrcbBase + SetMember(r13)
    li r5, TargetSet
Acknowledge:
    mfmsr r7
    SetMsrLimited 13
    lwarx r6, r5, r3
    xor r6, r6, r4
    stwcx. r6, r5, r3
    SetMsrLimited 7
    bc 6, 2, Acknowledge
    blr
KiIpiSignalPacketDone endp

KiIpiInterrupt proc
    std r31, -10h(r1)
    mflr r31
    std r29, -20h(r1)
    std r30, -18h(r1)
    stwu r1, -70h(r1)
PrologueEnd::
    stw r3, 8(r1)
    mr r30, r4
    li r6, IPI_LEVEL
    stb r6, KPCR.m_currentIrql(r13)
    std r6, 8(r5)
    eieio
    ld r6, 8(r5)
    li r7, -8000h
    SetMsrLimited 7

    ; Take a snapshot and clear the outstanding request bits in one exchange.
    li r0, 0
    addi r4, r13, PrcbBase + RequestSummary
TakeRequests:
    mfmsr r5
    SetMsrLimited 13
    lwarx r29, r0, r4
    stwcx. r0, r0, r4
    SetMsrLimited 5
    bc 6, 2, TakeRequests
    andi. r0, r29, IPI_FREEZE
    bc 15, 2, CheckDump
    CallWithTrapFrame KdFreezeTargetExecution
CheckDump:
    andi. r0, r29, IPI_DUMP_STATE
    bc 15, 2, ProcessPacket
    CallWithTrapFrame DumpProcessorDumpState
ProcessPacket:
    bl KiIpiProcessPacket
    andi. r3, r29, IPI_APC
    bc 15, 2, CheckDispatch
    stb r3, KPCR.ApcInterruptPending(r13)
CheckDispatch:
    andi. r3, r29, IPI_DISPATCH
    bc 15, 2, CheckBackground
    stb r3, KPCR.DispatchInterruptPending(r13)
CheckBackground:
    andi. r3, r29, IPI_START_BACKGROUND
    bc 15, 2, Done
    stb r3, KPCR.StartBackgroundScheduling(r13)
    stb r3, KPCR.QuantumEnd(r13)
Done:
    li r0, 0
    SetMsrLimited 0
    lis r5, 7FFFh
    rlwimi r5, r13, 0, 16, 31
    stb r30, KPCR.m_currentIrql(r13)
    std r30, 68h(r5)
    eieio
    ld r30, 8(r5)
    lwz r3, 8(r1)
    mtlr r31
    ld r29, 50h(r1)
    ld r30, 58h(r1)
    ld r31, 60h(r1)
    addi r1, r1, 70h
    blr
InterruptEnd::
KiIpiInterrupt endp

; Release the target slot before tail-calling the sender's worker.
KiIpiProcessPacket proc
    lwz r3, PrcbBase + SignalDone(r13)
    li r0, 0
    cmplwi r3, 0
    bclr 15, 2
    stw r0, PrcbBase + SignalDone(r13)
    lwz r7, WorkerRoutine(r3)
    lwz r4, CurrentPacket(r3)
    lwz r5, CurrentPacket + 4(r3)
    lwz r6, CurrentPacket + 8(r3)
    mtctr r7
    bctr
KiIpiProcessPacket endp

.pdata segment read
    dd offset KiIpiInterrupt
    dd 40000000h or (((InterruptEnd - KiIpiInterrupt) / 4) shl 8) or ((PrologueEnd - KiIpiInterrupt) / 4)
.pdata ends

end
