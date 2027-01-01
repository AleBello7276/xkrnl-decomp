include pcr.s

extern KeBugCheckEx:near
extern KiDeliverSoftwareInterrupt:near

DISPATCH_LEVEL equ 2
IRQL_NOT_GREATER_OR_EQUAL equ 9
IRQL_NOT_LESS_OR_EQUAL equ 0Ah

; The interrupt controller window uses the low half of the PCR address.
InterruptWindowHigh equ 7FFFh
InterruptPriority equ 8

SetHardwarePriority macro
    std r5, InterruptPriority(r11)
    eieio
    ld r5, InterruptPriority(r11)
endm

.code

KeRaiseIrqlToDpcLevel proc
    lbz r3, KPCR.m_currentIrql(r13)
    li r5, DISPATCH_LEVEL
    stb r5, KPCR.m_currentIrql(r13)
    cmplw r3, r5
    bclr 7, 1
    b KiBugCheckIrqlNotGreaterOrEqual
KeRaiseIrqlToDpcLevel endp

KfRaiseIrql proc
    mr r5, r3
    lbz r3, KPCR.m_currentIrql(r13)
    stb r5, KPCR.m_currentIrql(r13)
    lis r11, InterruptWindowHigh
    rlwimi r11, r13, 0, 16, 31
    cmplw r3, r5
    SetHardwarePriority
    bclr 7, 1
KfRaiseIrql endp

; Both errors pass the old and requested levels to KeBugCheckEx.
KiBugCheckIrqlNotGreaterOrEqual proc
    mr r4, r3
    li r3, IRQL_NOT_GREATER_OR_EQUAL
BugCheckIrql::
    li r6, 0
    li r7, 0
    b KeBugCheckEx
KiBugCheckIrqlNotGreaterOrEqual endp

KfLowerIrql proc
    lbz r4, KPCR.m_currentIrql(r13)
    cmplw r3, r4
    bc 14, 1, InvalidLevel
    cmplwi r3, DISPATCH_LEVEL
    stb r3, KPCR.m_currentIrql(r13)
    lis r11, InterruptWindowHigh
    rlwimi r11, r13, 0, 16, 31
    mr r5, r3
    SetHardwarePriority
    bclr 6, 0

    ; Check both pending software interrupt bytes after lowering below DPC level.
    lhz r4, KPCR.DispatchInterruptPending(r13)
    cmplw r3, r4
    bclr 7, 0
    b KiDeliverSoftwareInterrupt
InvalidLevel:
    mr r5, r3
    li r3, IRQL_NOT_LESS_OR_EQUAL
    b BugCheckIrql
KfLowerIrql endp

end
