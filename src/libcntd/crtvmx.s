option dotname

; ML encodes stvx128 as stvlx128. Encode the indexed store with the low
; five vector register bits at 21 and the two extension bits at 2.
StoreVector128 macro Reg, Base, Index
    dd 100001C3h or ((Reg and 31) shl 21) or (Base shl 16) or (Index shl 11) or ((Reg shr 5) shl 2)
endm

; Callers branch to the first register in the range they need. Each bank
; ends immediately below its own save-area limit in r12.
VectorSlot macro Routine, Op, Reg, Limit
    public Routine&_&Reg
Routine&_&Reg::
    li r11, (Reg - Limit) * 16
    Op Reg, 11, 12
endm

VectorBank macro Routine, Op, First, Limit
    local Reg
    Reg = First
    while Reg lt Limit
        VectorSlot Routine, Op, %Reg, Limit
        Reg = Reg + 1
    endm
    blr
endm

.code

__savevmx proc
    VectorBank __savevmx, stvx, 14, 32
    VectorBank __savevmx, StoreVector128, 64, 128
SaveEnd::
__savevmx endp

__restvmx proc
    VectorBank __restvmx, lvx, 14, 32
    VectorBank __restvmx, lvx128, 64, 128
RestoreEnd::
__restvmx endp

; Both banks share one unwind record in each direction.
.pdata segment read
    dd offset __savevmx_14
    dd ((SaveEnd - __savevmx) / 4) * 101h
    dd offset __restvmx_14
    dd 80000000h or (((RestoreEnd - __restvmx) / 4) * 101h)
.pdata ends

end
