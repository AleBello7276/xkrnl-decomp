#pragma once

#include <types.h>

#define WIDTH(Type, Size) typedef char Size_##Type[(sizeof(Type) == (Size)) ? 1 : -1]
#define OFFSET(Type, Field, Value) \
    typedef char Offset_##Type##_##Field[(offsetof(Type, Field) == (Value)) ? 1 : -1]
