// slang-remastered-language-directive.h
#pragma once

///
/// This file declares the language-directive scan of the lexer of the remastered front
/// end, which finds the language-directive line of a source unit: the line on which the
/// language directive of the source unit begins, such as `#language slang remastered`.
/// `lexer.md` describes the scan, and says why it uses no other file of the front end
/// but an imported-names header.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"

namespace SlangRemastered
{

/// Find the language-directive line of a source unit.
///
/// The language-directive line of a source unit is the line on which the language
/// directive of the source unit begins. The section "Language Directive" of the chapter on
/// lexical structure of the specification, `spec/specification/lexical.md`, says which
/// line of a source unit is its language-directive line, and when a source unit has
/// none.
///
/// `text` is the text in which the function looks for the line, in the UTF-8 encoding:
/// the whole of a source unit that is a single code block, or a code block of a source
/// unit, which begins a line. Where this documentation says "the source unit", it means
/// that text. `text` can be empty, and it
/// can be a default-constructed `UnownedStringSlice`, whose `begin()` and `end()` are
/// null. It can begin with a byte-order mark, which is not part of the first line. `text`
/// need not be well-formed UTF-8: the function compares bytes and decodes no character.
/// Apart from the bytes of a byte-order mark at the start of `text`, a byte whose value
/// is outside the ASCII range matches none of the characters that the section names and
/// is part of no line break, whether or not the byte is part of a well-formed character.
///
/// Returns `true` when the source unit has a language-directive line, and then stores
/// that line in `outLanguageDirectiveLine`, as the part of `text` from the first
/// character of the line up to, but not including, the line break that ends the line, or
/// up to the end of `text`. Returns `false` when the source unit has no
/// language-directive line, and then leaves `outLanguageDirectiveLine` as it was.
///
/// The line that the function stores begins with `#language`, directly followed by a space,
/// a horizontal tab, or the end of the line. The function checks nothing else on that line.
///
bool findLanguageDirectiveLine(
    UnownedStringSlice text,
    UnownedStringSlice& outLanguageDirectiveLine);

} // namespace SlangRemastered
