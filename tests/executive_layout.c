// Offsets used by the 21256.18_D PowerPC code. Compile with the target compiler.
#include "layout.h"

#include <ex_d/alarm.h>
#include <ex_d/pool.h>
#include <ex_d/rwlock.h>
#include <ex_d/synch.h>
#include <ex_d/systime.h>
#include <ex_d/thread.h>
#include <ex_d/timer.h>
#include <halx_d/rtclock.h>

WIDTH(ETIMER, 0x80);
OFFSET(ETIMER, TimerApc, 0x44);
OFFSET(ETIMER, Lock, 0x74);

WIDTH(EX_ALARM, 0x10);
OFFSET(EX_ALARM, ListEntry, 0x8);

WIDTH(EX_READ_WRITE_LOCK, 0x38);
OFFSET(EX_READ_WRITE_LOCK, WriterEvent, 0x10);
OFFSET(EX_READ_WRITE_LOCK, ReaderSemaphore, 0x20);
OFFSET(EX_READ_WRITE_LOCK, SpinLock, 0x34);
