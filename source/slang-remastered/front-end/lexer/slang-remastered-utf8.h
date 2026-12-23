// slang-remastered-utf8.h
#pragma once

///
/// This file declares how the lexer of the remastered front end decodes a character of a
/// text in the UTF-8 encoding.
///
/// A character of a source unit is a Unicode scalar value, as the chapter on lexical
/// structure in the specification, `spec/specification/lexical.md`, defines it. The
/// decoding here is therefore strict: bytes that the Unicode Standard does not allow as
/// the UTF-8 encoding of a scalar value are not the encoding of a character.
///

#include "core/slang-string.h"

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
    Slang::Index byteCount;

    /// Whether the bytes are the UTF-8 encoding of a character, which is to say of a
    /// Unicode scalar value.
    ///
    bool isWellFormed;

    /// The scalar value of the character. It is 0 when `isWellFormed` is false.
    ///
    Slang::Char32 scalarValue;
};

/// Decode the bytes at the start of `text` as the UTF-8 encoding of a character.
///
/// `text` must not be empty. The function reads nothing outside `text`, so an encoding
/// that the end of `text` cuts short is not well formed.
///
/// When the bytes are not well formed, the result still says how many bytes belong
/// together, so that a caller can treat them as one unit and go on with the byte after
/// them. A byte that can begin no encoding is such a unit of its own.
///
DecodedCharacter decodeCharacter(Slang::UnownedStringSlice text);

} // namespace SlangRemastered
