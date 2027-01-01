; ML only accepts mtmsrd with L = 0. With L = 1 only EE and RI are updated.
SetMsrLimited macro regnum
    dd 7c010164h or (regnum shl 21)
endm
