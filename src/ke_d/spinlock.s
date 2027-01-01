include pcr.s
include ppc.inc

extern KeDispatcherLock:dword
extern KiBugCheckIrqlNotGreaterOrEqual:near
extern KiDeliverSoftwareInterrupt:near

DISPATCH_LEVEL equ 2
SpinProfileFlags equ 2C0h
SpinWaitTicks equ 2C8h

; The PCR address in r13 identifies the owner. Preserve CR7 across stwcx.
; so a busy lock and a lost reservation both take the failure path.
TryLock macro LockReg, OwnerReg, SavedMsr, Failure
    local Commit
    mfmsr r&SavedMsr
    SetMsrLimited 13
    lwarx OwnerReg, r0, LockReg
    cmplwi cr7, OwnerReg, 0
    bc 6, 30, Commit
    mr OwnerReg, r13
Commit:
    stwcx. OwnerReg, r0, LockReg
    SetMsrLimited SavedMsr
    bc 6, 30, Failure
    bc 6, 2, Failure
    lwsync
endm

AcquireLock macro LockReg, SavedMsr
    local Retry, Contended, CheckProfile, ReadStart, Spin, ReadEnd
    lwz r9, 0(LockReg)
    tweq r9, r13
Retry:
    TryLock LockReg, r9, SavedMsr, Contended
    blr
Contended:
    lwz r10, 0(LockReg)
    cmplw r10, r13
    bc 7, 2, CheckProfile
    tweq r10, r13
CheckProfile:
    lwz r6, SpinProfileFlags(r13)
    andi. r6, r6, 1
    bc 15, 2, Spin
ReadStart:
    mftb r6
    cmplwi r6, 0
    bc 14, 2, ReadStart
Spin:
    mr r31, r31
    lwz r11, 0(LockReg)
    cmplwi r11, 0
    bc 6, 2, Spin
    cmplwi r6, 0
    bc 15, 2, Retry

    ; Account only for time spent waiting for the owner to release.
ReadEnd:
    mftb r11
    cmplwi r11, 0
    bc 14, 2, ReadEnd
    subf r6, r6, r11
    mfmsr r7
    SetMsrLimited 13
    ld r11, SpinWaitTicks(r13)
    add r11, r11, r6
    std r11, SpinWaitTicks(r13)
    SetMsrLimited 7
    b Retry
endm

ReleaseLock macro
    lwz r11, 0(r3)
    tw 24, r11, r13
    li r0, 0
    lwsync
    stw r0, 0(r3)
endm

; Each dispatcher entry loads the global lock and falls through to the generic routine.
LoadDispatcherLock macro
    lis r3, offset KeDispatcherLock
    addi r3, r3, offset KeDispatcherLock
endm

.code

KfLockDispatcherDatabase proc
    LoadDispatcherLock
KfLockDispatcherDatabase endp

KfAcquireSpinLock proc
    mr r4, r3
    lbz r3, KPCR.m_currentIrql(r13)
    li r5, DISPATCH_LEVEL
    stb r5, KPCR.m_currentIrql(r13)
    cmplw r3, r5
    bc 14, 1, KiBugCheckIrqlNotGreaterOrEqual
    AcquireLock r4, 5
KfAcquireSpinLock endp

KfReleaseSpinLock proc
    ReleaseLock
    cmplwi r4, DISPATCH_LEVEL
    bclr 6, 0
    stb r4, KPCR.m_currentIrql(r13)
    mr r3, r4
    lhz r4, KPCR.DispatchInterruptPending(r13)
    cmplw r3, r4
    bclr 7, 0
    b KiDeliverSoftwareInterrupt
KfReleaseSpinLock endp

KiLockDispatcherDatabaseAtRaisedIrql proc
    LoadDispatcherLock
KiLockDispatcherDatabaseAtRaisedIrql endp

KeAcquireSpinLockAtRaisedIrql proc
    AcquireLock r3, 12
KeAcquireSpinLockAtRaisedIrql endp

KiUnlockDispatcherDatabaseFromRaisedIrql proc
    LoadDispatcherLock
KiUnlockDispatcherDatabaseFromRaisedIrql endp

KeReleaseSpinLockFromRaisedIrql proc
    ReleaseLock
    blr
KeReleaseSpinLockFromRaisedIrql endp

KeTryToAcquireSpinLockAtRaisedIrql proc
    lwz r9, 0(r3)
    tweq r9, r13
    TryLock r3, r0, 9, Busy
    li r3, 1
    blr
Busy:
    li r3, 0
    blr
KeTryToAcquireSpinLockAtRaisedIrql endp

end
