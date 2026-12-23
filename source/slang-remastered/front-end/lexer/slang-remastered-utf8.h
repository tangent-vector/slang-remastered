// slang-remastered-utf8.h
#pragma once

///
/// This file declares the decoding of one character of a text in the UTF-8 encoding.
///
/// The specification defines a source unit as a sequence of characters, each of which
/// is a Unicode scalar value, and UTF-8 is the encoding of a source unit as bytes. The
/// decoding of this file is therefore strict: bytes that the Unicode Standard does not
/// allow as the UTF-8 encoding of a scalar value are not the encoding of a character.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"

namespace SlangRemastered
{

/// What the bytes at the start of a text are, read as the UTF-8 encoding of a character.
///
struct DecodedCharacter
{
    /// The number of bytes that were decoded, which is at least 1.
    ///
    /// The bytes are the encoding of a character when `isWellFormed` is true. Otherwise
    /// they are the first byte of the text together with the continuation bytes that
    /// follow it directly, of which there are no more than the first byte calls for.
    ///
    Index byteCount;

    /// Are the bytes the UTF-8 encoding of a character, which is to say of a Unicode
    /// scalar value?
    ///
    bool isWellFormed;

    /// The scalar value of the character. It is 0 when `isWellFormed` is false.
    ///
    Char32 scalarValue;
};

/// Decode the bytes at the start of `text` as the UTF-8 encoding of a character.
///
/// `text` must not be empty. The function reads nothing outside `text`, so an encoding
/// that the end of `text` cuts short is not well formed.
///
/// When the bytes are not well formed, the result still says how many bytes belong
/// together, so that a caller can treat them as one unit and go on with the byte after
/// them. A byte that begins the encoding of no character is such a unit of its own:
/// a continuation byte, and each of the bytes 0xC0, 0xC1, and 0xF5 to 0xFF.
///
DecodedCharacter decodeCharacter(UnownedStringSlice text);

/// Is `codePoint` a Unicode scalar value?
///
/// A scalar value is a code point that is not a surrogate, so it is at most U+10FFFF and
/// outside the range from U+D800 to U+DFFF.
///
bool isUnicodeScalarValue(Char32 codePoint);

} // namespace SlangRemastered
