option dotname
include ppc.inc

extern KeDebugMonitorData:byte
extern KeWaitForSingleObject:near
extern KeSetEvent:near

; RTL_CRITICAL_SECTION (resource.h)
SpinCount equ 1
LockCount equ 16
RecursionCount equ 20
OwningThread equ 24

; Per-processor fields and monitor callback
CurrentThread equ 100h
Profile equ 2D0h
Notify equ 18h

.code

RtlEnterCriticalSection proc
    lwz r4, CurrentThread(r13)
    li r5, LockCount
    lbz r6, SpinCount(r3)
    cmplwi r6, 0
    bc 6, 2, SpinEnter
Acquire:
    ; Count starts at -1. Zero after increment means first ownership.
    mfmsr r8
    SetMsrLimited 13
    lwarx r7, r3, r5
    addi r7, r7, 1
    stwcx. r7, r3, r5
    SetMsrLimited 8
    bc 6, 2, Acquire
    lwsync
    cmpwi r7, 0
    bc 6, 2, CheckRecursion
    li r9, 1
    stw r4, OwningThread(r3)
    stw r9, RecursionCount(r3)
    blr
CheckRecursion:
    lwz r8, OwningThread(r3)
    lwz r9, RecursionCount(r3)
    cmplw r4, r8
    bc 6, 2, RtlpWaitCriticalSection
    addi r9, r9, 1
    stw r9, RecursionCount(r3)
    blr
SpinEnter:
    ; SpinCount stores iterations in units of 256.
    lwz r8, OwningThread(r3)
    slwi r6, r6, 8
    cmplw r4, r8
    bc 7, 2, TrySpin
AcquireRecursive:
    mfmsr r8
    SetMsrLimited 13
    lwarx r7, r3, r5
    addi r7, r7, 1
    stwcx. r7, r3, r5
    SetMsrLimited 8
    bc 6, 2, AcquireRecursive
    lwsync
    lwz r9, RecursionCount(r3)
    addi r9, r9, 1
    stw r9, RecursionCount(r3)
    blr
TrySpin:
    mfmsr r8
    SetMsrLimited 13
    lwarx r7, r3, r5
    cmpwi cr7, r7, -1
    bc 6, 30, CommitSpin
    addi r7, r7, 1
CommitSpin:
    stwcx. r7, r3, r5
    SetMsrLimited 8
    bc 6, 30, StartProfile
    bc 6, 2, TrySpin
    lwsync
    li r9, 1
    stw r4, OwningThread(r3)
    stw r9, RecursionCount(r3)
    blr
StartProfile:
    li r9, 0
    lwz r8, Profile(r13)
    cmpwi r8, 0
    bc 14, 2, SpinLoop
    lwz r9, 4(r8)
    andi. r9, r9, 1
    bc 15, 2, SpinLoop
ReadStart:
    mftb r9
    cmplwi r9, 0
    bc 14, 2, ReadStart
SpinLoop:
    ; Retry when free, or stop spinning once another waiter queues.
    lwz r7, LockCount(r3)
    cmpwi r7, -1
    bc 14, 2, TrySpin
    cmpwi r7, 0
    bc 14, 1, StopProfile
    mr r31, r31
    subi r6, r6, 1
    cmpwi r6, 0
    bc 7, 2, SpinLoop
    cmplwi r9, 0
    bc 15, 2, Acquire
ReadExpired:
    mftb r10
    cmplwi r10, 0
    bc 14, 2, ReadExpired
    subf r9, r9, r10
    mfmsr r11
    SetMsrLimited 13
    ld r10, 8(r8)
    add r10, r10, r9
    std r10, 8(r8)
    SetMsrLimited 11
    b Acquire
StopProfile:
    cmplwi r9, 0
    bc 15, 2, Acquire
ReadContended:
    mftb r10
    cmplwi r10, 0
    bc 14, 2, ReadContended
    subf r9, r9, r10
    mfmsr r11
    SetMsrLimited 13
    ld r10, 8(r8)
    add r10, r10, r9
    std r10, 8(r8)
    SetMsrLimited 11
    b Acquire
RtlEnterCriticalSection endp

; Notify the debug monitor on each side of the wait when profiling.
RtlpWaitCriticalSection proc
    std r31, -8(r1)
    mflr r31
    std r30, -16(r1)
    stwu r1, -96(r1)
WaitPrologueEnd::
    mr r30, r3
    lwz r8, Profile(r13)
    cmpwi r8, 0
    bc 14, 2, WaitForLock
    lis r8, offset KeDebugMonitorData
    lwz r8, offset KeDebugMonitorData(r8)
    cmpwi r8, 0
    bc 14, 2, WaitForLock
    mr r4, r3
    li r3, 129
    lwz r8, Notify(r8)
    cmpwi r8, 0
    bc 14, 2, WaitForLock
    mtctr r8
    bctrl
    mr r3, r30
WaitForLock:
    li r4, 8
    li r5, 0
    li r6, 0
    li r7, 0
    bl KeWaitForSingleObject
    lwz r4, CurrentThread(r13)
    li r8, 1
    stw r4, OwningThread(r30)
    stw r8, RecursionCount(r30)
    lwz r8, Profile(r13)
    cmpwi r8, 0
    bc 14, 2, WaitDone
    lis r8, offset KeDebugMonitorData
    lwz r8, offset KeDebugMonitorData(r8)
    cmpwi r8, 0
    bc 14, 2, WaitDone
    mr r4, r30
    li r3, 130
    lwz r8, Notify(r8)
    cmpwi r8, 0
    bc 14, 2, WaitDone
    mtctr r8
    bctrl
WaitDone:
    mtlr r31
    ld r30, 80(r1)
    ld r31, 88(r1)
    addi r1, r1, 96
    blr
WaitEnd::
RtlpWaitCriticalSection endp

; Only the last recursive release clears ownership and wakes a waiter.
RtlLeaveCriticalSection proc
    lwz r4, RecursionCount(r3)
    li r5, LockCount
    subic. r4, r4, 1
    stw r4, RecursionCount(r3)
    bc 6, 2, ReleaseRecursive
    stw r4, OwningThread(r3)
    lwsync
Release:
    mfmsr r7
    SetMsrLimited 13
    lwarx r6, r3, r5
    subi r6, r6, 1
    stwcx. r6, r3, r5
    SetMsrLimited 7
    bc 6, 2, Release
    cmpwi r6, -1
    bclr 15, 2
    b RtlpUnWaitCriticalSection
ReleaseRecursive:
    mfmsr r7
    SetMsrLimited 13
    lwarx r6, r3, r5
    subi r6, r6, 1
    stwcx. r6, r3, r5
    SetMsrLimited 7
    bc 6, 2, ReleaseRecursive
    blr
RtlLeaveCriticalSection endp

RtlpUnWaitCriticalSection proc
    std r31, -72(r1)
    mflr r31
    stwu r1, -80(r1)
UnWaitPrologueEnd::
    li r4, 1
    li r5, 0
    bl KeSetEvent
    mtlr r31
    ld r31, 8(r1)
    addi r1, r1, 80
    blr
UnWaitEnd::
RtlpUnWaitCriticalSection endp

RtlTryEnterCriticalSection proc
    lwz r4, CurrentThread(r13)
    li r5, LockCount
TryAcquire:
    mfmsr r7
    SetMsrLimited 13
    lwarx r6, r3, r5
    cmpwi cr6, r6, -1
    bc 6, 26, CommitTry
    addi r6, r6, 1
CommitTry:
    stwcx. r6, r3, r5
    SetMsrLimited 7
    bc 6, 26, TryRecursive
    bc 6, 2, TryAcquire
    lwsync
    li r8, 1
    stw r4, OwningThread(r3)
    stw r8, RecursionCount(r3)
    li r3, 1
    blr
TryRecursive:
    lwz r7, OwningThread(r3)
    lwz r8, RecursionCount(r3)
    cmplw r4, r7
    bc 6, 2, TryFailed
IncrementRecursive:
    mfmsr r7
    SetMsrLimited 13
    lwarx r6, r3, r5
    addi r6, r6, 1
    stwcx. r6, r3, r5
    SetMsrLimited 7
    bc 6, 2, IncrementRecursive
    lwsync
    addi r8, r8, 1
    stw r8, RecursionCount(r3)
    li r3, 1
    blr
TryFailed:
    li r3, 0
    blr
RtlTryEnterCriticalSection endp

; Packed PowerPC unwind records give body and prologue lengths in instructions.
UnwindInfo macro Routine, PrologueEnd, RoutineEnd
    dd offset Routine
    dd 40000000h or (((RoutineEnd - Routine) / 4) shl 8) or ((PrologueEnd - Routine) / 4)
endm

.pdata segment read
    UnwindInfo RtlpWaitCriticalSection, WaitPrologueEnd, WaitEnd
    UnwindInfo RtlpUnWaitCriticalSection, UnWaitPrologueEnd, UnWaitEnd
.pdata ends

end
