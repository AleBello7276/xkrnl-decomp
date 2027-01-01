option dotname

; Each entry starts with the first nonvolatile register that the caller uses.
; r12 points just beyond the last floating-point save slot.
FloatSlots macro Routine, Op
    local Slot
    for Reg, <14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31>
        public Routine&_&Reg
Routine&_&Reg::
        Slot = (Reg - 32) * 8
        Op fp&Reg, Slot(r12)
    endm
    blr
endm

.code

__savefpr proc
    FloatSlots __savefpr, stfd
SaveEnd::
__savefpr endp

__restfpr proc
    FloatSlots __restfpr, lfd
RestoreEnd::
__restfpr endp

; The complete register sequence is a single prologue or epilogue.
.pdata segment read
    dd offset __savefpr
    dd ((SaveEnd - __savefpr) / 4) * 101h
    dd offset __restfpr
    dd 80000000h or (((RestoreEnd - __restfpr) / 4) * 101h)
.pdata ends

end
