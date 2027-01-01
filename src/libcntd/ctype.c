#include "ctype.h"

#define TWO(x) (x), (x)
#define FOUR(x) TWO(x), TWO(x)
#define EIGHT(x) FOUR(x), FOUR(x)
#define SIXTEEN(x) EIGHT(x), EIGHT(x)
#define THIRTY_TWO(x) SIXTEEN(x), SIXTEEN(x)

// The wide table also treats the horizontal tab as a blank.
#define ASCII_CLASSES(tab)                                                                                   \
    EIGHT(_CONTROL), _CONTROL, (tab), FOUR(_CONTROL | _SPACE), TWO(_CONTROL),                                \
    SIXTEEN(_CONTROL),                                                                                       \
    _SPACE | _BLANK, _PUNCT, TWO(_PUNCT), FOUR(_PUNCT), EIGHT(_PUNCT),                                      \
    EIGHT(_DIGIT | _HEX), TWO(_DIGIT | _HEX), FOUR(_PUNCT), TWO(_PUNCT),                                     \
    _PUNCT, FOUR(_UPPER | _HEX), TWO(_UPPER | _HEX), SIXTEEN(_UPPER), FOUR(_UPPER), FOUR(_PUNCT), _PUNCT,  \
    _PUNCT, FOUR(_LOWER | _HEX), TWO(_LOWER | _HEX), SIXTEEN(_LOWER), FOUR(_LOWER), FOUR(_PUNCT), _CONTROL

// Allow signed char values and EOF below the byte range. The high bytes have no class in the C locale.
const unsigned short __newctype[128 + 256] = {
    THIRTY_TWO(0), THIRTY_TWO(0), THIRTY_TWO(0), THIRTY_TWO(0),
    ASCII_CLASSES(_CONTROL | _SPACE),
};

const unsigned short _wctype[] = {
    0, // EOF
    ASCII_CLASSES(_CONTROL | _SPACE | _BLANK),
    THIRTY_TWO(_CONTROL), // 80-9F
    _SPACE | _BLANK, SIXTEEN(_PUNCT), _PUNCT, TWO(_DIGIT | _PUNCT), FOUR(_PUNCT), _PUNCT,
    _DIGIT | _PUNCT, FOUR(_PUNCT), TWO(_PUNCT),
    SIXTEEN(_UPPER), FOUR(_UPPER), TWO(_UPPER), _UPPER, _PUNCT, FOUR(_UPPER), TWO(_UPPER), _UPPER,
    SIXTEEN(_LOWER), EIGHT(_LOWER), _PUNCT, EIGHT(_LOWER), _UPPER,
};

const unsigned short* _pctype = __newctype + 128;
const unsigned short* _pwctype = _wctype + 1;

const unsigned short* __pctype_func(void) {
    return _pctype;
}
