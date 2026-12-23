// unit-test-utf8.cpp

//
// This file tests `decodeCharacter`, which `slang-remastered-utf8.h` declares: which
// bytes it decodes as the UTF-8 encoding of a character, and how many bytes it treats as
// one unit where the bytes encode no character.
//

#include "slang-remastered/front-end/lexer/slang-remastered-utf8.h"
#include "unit-test/slang-unit-test.h"

using Slang::Char32;
using Slang::Index;
using Slang::toSlice;
using Slang::UnownedStringSlice;
using SlangRemastered::decodeCharacter;
using SlangRemastered::DecodedCharacter;

/// Does `decodeCharacter` decode the start of `text` as the encoding of the scalar value
/// `expectedScalarValue` in `expectedByteCount` bytes?
///
static bool doesDecodeCharacter(
    UnownedStringSlice text,
    Index expectedByteCount,
    Char32 expectedScalarValue)
{
    const DecodedCharacter character = decodeCharacter(text);
    if (!character.isWellFormed)
        return false;
    if (character.byteCount != expectedByteCount)
        return false;
    return character.scalarValue == expectedScalarValue;
}

/// Does `decodeCharacter` find that the start of `text` encodes no character, and treat
/// `expectedByteCount` bytes as one unit?
///
static bool doesDecodeNoCharacter(UnownedStringSlice text, Index expectedByteCount)
{
    const DecodedCharacter character = decodeCharacter(text);
    if (character.isWellFormed)
        return false;
    if (character.scalarValue != 0)
        return false;
    return character.byteCount == expectedByteCount;
}

// The test `utf8DecodesCharacters` checks the encodings of each length, at the lowest
// and the highest scalar value that each length encodes, and that decoding stops after
// one character.
//
SLANG_UNIT_TEST(utf8DecodesCharacters, NoRenderApi)
{
    // An encoding of one byte holds a scalar value up to U+007F. The zero byte is the
    // encoding of U+0000.
    //
    SLANG_CHECK(doesDecodeCharacter(toSlice("\0"), 1, 0x0));
    SLANG_CHECK(doesDecodeCharacter(toSlice("a"), 1, 0x61));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\x7F"), 1, 0x7F));

    // An encoding of two bytes holds a scalar value from U+0080 to U+07FF.
    //
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xC2\x80"), 2, 0x80));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xC3\xA9"), 2, 0xE9));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xDF\xBF"), 2, 0x7FF));

    // An encoding of three bytes holds a scalar value from U+0800 to U+FFFF, apart from
    // the surrogates, which lie between U+D7FF and U+E000.
    //
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xE0\xA0\x80"), 3, 0x800));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xE2\x82\xAC"), 3, 0x20AC));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xED\x9F\xBF"), 3, 0xD7FF));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xEE\x80\x80"), 3, 0xE000));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xEF\xBF\xBF"), 3, 0xFFFF));

    // An encoding of four bytes holds a scalar value from U+10000 to U+10FFFF.
    //
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xF0\x90\x80\x80"), 4, 0x10000));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xF0\x9F\x98\x80"), 4, 0x1F600));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xF4\x8F\xBF\xBF"), 4, 0x10FFFF));

    // Decoding takes one character and leaves what follows it, a continuation byte
    // included.
    //
    SLANG_CHECK(doesDecodeCharacter(toSlice("ab"), 1, 0x61));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xC3\xA9\xC3\xA9"), 2, 0xE9));
    SLANG_CHECK(doesDecodeCharacter(toSlice("\xC3\xA9\x80"), 2, 0xE9));
}

// The test `utf8DecodesNoCharacterFromIllFormedBytes` checks each way in which bytes can
// fail to be the encoding of a character, and the number of bytes that are one unit in
// each case.
//
SLANG_UNIT_TEST(utf8DecodesNoCharacterFromIllFormedBytes, NoRenderApi)
{
    // A byte that begins no encoding is a unit of its own: a continuation byte, and a
    // byte that would begin an encoding of five bytes or more.
    //
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\x80"), 1));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xBF\x80"), 1));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF8\x88\x80\x80\x80"), 1));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xFF"), 1));

    // An encoding that the end of the text cuts short is a unit of the bytes that are
    // there.
    //
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xC3"), 1));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xE2\x82"), 2));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF0\x9F\x98"), 3));

    // An encoding that a byte other than a continuation byte cuts short is a unit of
    // the bytes before that byte.
    //
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xC3("), 1));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xE2\x82("), 2));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF0\x9F\xC3\xA9"), 2));

    // A complete encoding encodes no character when a shorter encoding could hold its
    // value.
    //
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xC0\x80"), 2));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xC1\xBF"), 2));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xE0\x9F\xBF"), 3));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF0\x8F\xBF\xBF"), 4));

    // A complete encoding encodes no character when its value is a surrogate, or is
    // above U+10FFFF.
    //
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xED\xA0\x80"), 3));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xED\xBF\xBF"), 3));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF4\x90\x80\x80"), 4));
    SLANG_CHECK(doesDecodeNoCharacter(toSlice("\xF7\xBF\xBF\xBF"), 4));
}
