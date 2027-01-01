#include "byteswap.h"

#include <intrinsics.h>

USHORT RtlUshortByteSwap(USHORT Source) {
    return _byteswap_ushort(Source);
}
