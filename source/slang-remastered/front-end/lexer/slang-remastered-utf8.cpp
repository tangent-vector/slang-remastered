// slang-remastered-utf8.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-utf8.h"

#include <algorithm>

//
// # Decoding a Character
//
// This file implements `decodeCharacter`.
//
// In the UTF-8 encoding, the first byte of the encoding of a character says how many
// bytes the encoding has, and every further byte is a continuation byte. We decode in
// three steps:
//
// - Find the length that the first byte calls for.
// - Count the continuation bytes that follow the first byte, up to that length.
// - Assemble the code point from the bits of the bytes, and check that the bytes are
//   the one encoding that UTF-8 allows for it.
//
// We do not use `getUnicodePointFromUTF8` of `core/slang-char-encode.h`, because that
// function accepts surrogates and encodings of up to seven bytes, and it does not tell
// its caller how many bytes belong together when the bytes are not well formed.
//

namespace SlangRemastered
{

using Slang::Char32;
using Slang::Index;
using Slang::UnownedStringSlice;

/// Get the number of bytes of the UTF-8 encoding of a character, going by `firstByte`,
/// the first byte of that encoding.
///
/// Returns 0 when the encoding of no character begins with `firstByte`.
///
static Index getUTF8EncodingLengthFromFirstByte(uint8_t firstByte)
{
    // The high bits of the first byte of an encoding give its length: `0` for one byte,
    // which is an ASCII character, and `110`, `1110` and `11110` for two, three and four
    // bytes.
    //
    if (firstByte < 0x80)
        return 1;

    // A byte that begins with the bits `10` is a continuation byte, which never comes
    // first.
    //
    if (firstByte < 0xC0)
        return 0;

    if (firstByte < 0xE0)
        return 2;
    if (firstByte < 0xF0)
        return 3;
    if (firstByte < 0xF8)
        return 4;

    // A byte that begins with five one-bits would begin an encoding of five bytes or
    // more, and UTF-8 has none.
    //
    return 0;
}

/// Get the number of bytes of the UTF-8 encoding of the Unicode scalar value
/// `scalarValue`.
///
static Index getUTF8EncodingLength(Char32 scalarValue)
{
    if (scalarValue < 0x80)
        return 1;
    if (scalarValue < 0x800)
        return 2;
    if (scalarValue < 0x10000)
        return 3;
    return 4;
}

/// Is `codePoint` a Unicode scalar value?
///
static bool isScalarValue(Char32 codePoint)
{
    // The code points from U+D800 to U+DFFF are the surrogates, which are not scalar
    // values, and no code point is above U+10FFFF.
    //
    if (codePoint >= 0xD800 && codePoint <= 0xDFFF)
        return false;
    return codePoint <= 0x10FFFF;
}

/// Get the number of continuation bytes of the UTF-8 encoding that follow the first
/// byte of `text` directly, counting no more than `maxCount` of them.
///
/// `text` must not be empty.
///
static Index getContinuationByteCount(UnownedStringSlice text, Index maxCount)
{
    const Index followingByteCount = text.getLength() - 1;
    const Index limit = std::min(maxCount, followingByteCount);
    for (Index count = 0; count < limit; ++count)
    {
        if (!Slang::isUtf8ContinuationByte(text[1 + count]))
            return count;
    }
    return limit;
}

DecodedCharacter decodeCharacter(UnownedStringSlice text)
{
    SLANG_ASSERT(text.getLength() > 0);
    const uint8_t firstByte = uint8_t(text[0]);

    // A byte that begins no encoding is a unit of its own, so that a caller goes on
    // with the byte after it.
    //
    const Index encodingLength = getUTF8EncodingLengthFromFirstByte(firstByte);
    if (encodingLength == 0)
        return DecodedCharacter{1, false, 0};

    // An ASCII character is its own encoding.
    //
    if (encodingLength == 1)
        return DecodedCharacter{1, true, firstByte};

    // The encoding is complete when as many continuation bytes follow the first byte as
    // the first byte calls for. Where fewer follow, the first byte and those that do
    // follow are the unit, and the byte after them begins something else.
    //
    const Index byteCount = 1 + getContinuationByteCount(text, encodingLength - 1);
    if (byteCount < encodingLength)
        return DecodedCharacter{byteCount, false, 0};

    // The first byte holds the highest bits of the code point, in the bits below the
    // ones that give the length. Each continuation byte holds six more bits.
    //
    Char32 codePoint = firstByte & (0x7F >> encodingLength);
    for (Index byteIndex = 1; byteIndex < byteCount; ++byteIndex)
        codePoint = (codePoint << 6) | (uint8_t(text[byteIndex]) & 0x3F);

    // The bytes are well formed when they hold a scalar value in the shortest encoding
    // that can hold it. UTF-8 allows no longer encoding, so that each character has
    // exactly one.
    //
    if (!isScalarValue(codePoint))
        return DecodedCharacter{byteCount, false, 0};
    if (getUTF8EncodingLength(codePoint) != encodingLength)
        return DecodedCharacter{byteCount, false, 0};

    return DecodedCharacter{byteCount, true, codePoint};
}

} // namespace SlangRemastered
