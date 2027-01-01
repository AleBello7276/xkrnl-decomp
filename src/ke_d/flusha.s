CacheLineShift equ 7
CacheLineSize equ 1 shl CacheLineShift
FlushEntireTb equ 3
FlushSingleTb equ 4

; Include partial lines at both ends. The address is in r3 and the byte count in r4.
CacheRange macro DataOp, InvalidateInstructions
    local NextLine
    cmplwi r4, 0
    bclr 14, 2
    clrlwi r5, r3, 32 - CacheLineShift
    add r4, r4, r5
    addi r4, r4, CacheLineSize - 1
    srwi r4, r4, CacheLineShift
    clrrwi r3, r3, CacheLineShift
    mtctr r4
NextLine:
    DataOp r0, r3
    if InvalidateInstructions
        icbi r0, r3
    endif
    addi r3, r3, CacheLineSize
    bc 25, 0, NextLine
    sync
    isync
    blr
endm

.code

KeFlushCacheRange proc
    CacheRange dcbf, 1
KeFlushCacheRange endp

KeSweepIcacheRange proc
    CacheRange dcbst, 1
KeSweepIcacheRange endp

KeSweepDcacheRange proc
    CacheRange dcbst, 0
KeSweepDcacheRange endp

KeFlushCurrentEntireTb proc
    li r0, FlushEntireTb
    sc
    blr
KeFlushCurrentEntireTb endp

KeFlushCurrentSingleTb proc
    li r0, FlushSingleTb
    sc
    blr
KeFlushCurrentSingleTb endp

end
