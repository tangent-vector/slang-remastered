// slang-remastered-language-directive.h
#pragma once

///
/// This file declares the language-directive scan of the remastered front end, which
/// finds the directive line of a source unit: the line that holds the language directive
/// of the source unit, such as `#language slang remastered`. `lexer.md` describes the
/// scan, and says why it is separate from the rest of the lexer.
///

#include "core/slang-string.h"

namespace SlangRemastered
{

/// Find the directive line of a source unit.
///
/// The directive line of a source unit is the line that holds the language directive of
/// the source unit. The section "Language Directive" of the chapter on lexical structure
/// of the specification, `spec/specification/lexical.md`, says which line of a source
/// unit is its directive line, and when a source unit has none.
///
/// `text` is the whole of a source unit, in the UTF-8 encoding, and it can begin with a
/// byte-order mark. `text` need not be well formed: every character that decides the
/// answer is an ASCII character, and the function treats a byte that is not an ASCII
/// character as a character that is none of those.
///
/// Returns `true` when the source unit has a directive line, and then stores that line in
/// `outDirectiveLine`, as the part of `text` from the first character of the line up to,
/// but not including, the line break that ends the line, or up to the end of `text`.
/// Returns `false` when the source unit has no directive line, and then leaves
/// `outDirectiveLine` as it was.
///
/// The function decides only which line is the directive line. It does not check the
/// language directive on that line, which can be malformed, and which can name any
/// language.
///
bool findLanguageDirectiveLine(
    Slang::UnownedStringSlice text,
    Slang::UnownedStringSlice& outDirectiveLine);

} // namespace SlangRemastered
