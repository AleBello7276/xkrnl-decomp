option dotname

; Entry N saves or restores registers N through 31. The caller passes the
; return address in r12, in the word just above the nonvolatile slots.
GeneralSlots macro Routine, Op
    local Slot
    for Reg, <14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31>
        public Routine&_&Reg
Routine&_&Reg::
        Slot = (Reg - 33) * 8
        Op r&Reg, Slot(r1)
    endm
endm

.code

__savegprlr proc
    GeneralSlots __savegprlr, std
    stw r12, -8(r1)
    blr
SaveEnd::
__savegprlr endp

__restgprlr proc
    GeneralSlots __restgprlr, ld
    lwz r12, -8(r1)
    mtlr r12
    blr
RestoreEnd::
__restgprlr endp

; The termination funclet receives its establisher frame in r12.
public __C_ExecuteTerminationHandler
__C_ExecuteTerminationHandler label near
fn_8014D414 proc
    mtctr r4
    mr r12, r5
    bctr
fn_8014D414 endp

; Each sequence has the same prologue and function instruction count.
.pdata segment read
    dd offset __savegprlr
    dd ((SaveEnd - __savegprlr) / 4) * 101h
    dd offset __restgprlr_14
    dd 80000000h or (((RestoreEnd - __restgprlr) / 4) * 101h)
.pdata ends

end
