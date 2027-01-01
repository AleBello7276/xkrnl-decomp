KPCR struct
    TlsData dd ?
    Reserved04 db 4 dup (?)
    DispatchInterruptPending db ?
    ApcInterruptPending db ?
    Reserved0A db 2 dup (?)
    DpcProcessType db ?
    QuantumEnd db ?
    TimerRequest db ?
    Reserved0F db ?
    FpuOwner dd ?
    VmxOwner dd ?
    m_currentIrql db ?
    BackgroundScheduling db ?
    StartBackgroundScheduling db ?
    StopBackgroundScheduling db ?
    TimerHand dd ?
    Reserved20 db 72 dup (?)
    CurrentDpcRoutine dd ?
    Reserved6C db 4 dup (?)
    m_stackPtr dd ?
    Reserved74 db 12 dup (?)
    InterruptRoutine dd 32 dup (?)
    CurrentThread dd ?
    pad3       db 8 dup (?)
    m_ProcessorNum db ?
KPCR ends
