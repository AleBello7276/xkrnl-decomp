; The debug monitor identifies each service by the immediate in the trap.
StringLength equ 0
StringMaximumLength equ 2
StringBuffer equ 4

DebugTrap macro Service
    twi 31, r0, Service
    blr
endm

StringTrap macro Service
    lhz r4, StringLength(r3)
    lwz r3, StringBuffer(r3)
    DebugTrap Service
endm

.code

DbgBreakPoint proc
    DebugTrap 16h
DbgBreakPoint endp

DbgBreakPointWithStatus proc
    DebugTrap 16h
DbgBreakPointWithStatus endp

DebugPrompt proc
    lhz r6, StringMaximumLength(r4)
    lwz r5, StringBuffer(r4)
    lhz r4, StringLength(r3)
    lwz r3, StringBuffer(r3)
    DebugTrap 15h
DebugPrompt endp

DebugLoadImageSymbols proc
    DebugTrap 17h
DebugLoadImageSymbols endp

DebugUnLoadImageSymbols proc
    DebugTrap 18h
DebugUnLoadImageSymbols endp

DebugPrint proc
    StringTrap 14h
DebugPrint endp

DebugRtlAssert proc
    StringTrap 1Ah
DebugRtlAssert endp

DebugRtlRip proc
    StringTrap 1Bh
DebugRtlRip endp

end
