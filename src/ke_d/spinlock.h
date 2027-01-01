#pragma once

#include <krnl.h>

/* */
void KfReleaseSpinLock(PKSPIN_LOCK, KIRQL);

/* */
KIRQL KfAcquireSpinLock(PKSPIN_LOCK);

/* */
void KeAcquireSpinLockAtRaisedIrql(PKSPIN_LOCK pSpinLock);
BOOLEAN KeTryToAcquireSpinLockAtRaisedIrql(PKSPIN_LOCK Lock);

/* */
void KeReleaseSpinLockFromRaisedIrql(PKSPIN_LOCK pSpinLock);
