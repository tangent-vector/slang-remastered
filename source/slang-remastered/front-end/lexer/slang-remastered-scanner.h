// slang-remastered-scanner.h
#pragma once

///
/// This file declares the scanner of the remastered front end: the part of the lexer
/// that scans the lexeme at the start of a text. `lexer.md` describes the lexer, and
/// defines the terms *source unit*, *lexeme*, *lexeme kind*, *spelling* and *scan*.
///

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "slang-remastered/front-end/slang-remastered-front-end-imported-names.h"

namespace SlangRemastered
{

/// A lexeme that the scanner has scanned from the start of a text.
///
/// The comments on the fields describe a value that holds such a lexeme, and they need
/// not hold for another value of the type.
///
struct ScannedLexeme
{
    /// The kind of the lexeme.
    ///
    LexemeKind kind;

    /// The spelling of the lexeme, as a part of the text that the scanner scanned the
    /// lexeme from.
    ///
    /// That part begins where the text begins, and it is never empty. It refers to the
    /// bytes of the text and holds no copy of them, so it is valid only while they are.
    ///
    UnownedStringSlice spelling;
};

/// Try to scan the lexeme at the start of a text.
///
/// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
/// says which lexeme a text begins with: its lexical grammar gives the forms of the
/// lexemes, and its prose says where a lexeme ends, and which kind a lexeme has when the
/// productions of two lexeme kinds both match it. The scanner does not scan every lexeme
/// of that grammar yet: it scans the lexemes of each lexeme kind that the schema
/// `slang-remastered-lexeme-defs.lua` defines, and no lexeme of another kind. The step of
/// the chapter's section "Phases" that eliminates escaped line breaks is inherited draft,
/// as `docs/remastered/README.md` defines the term: the new language has no escaped line
/// breaks, so the scanner eliminates none.
///
/// The scanner treats `text` as the rest of a source unit: the end of `text` is the end
/// of the source unit for the rules of the chapter, and the scanner examines no byte
/// outside `text`. The lexeme that it scans is a lexeme of a source unit when `text` is
/// the part of that source unit from the start of one of its lexemes to the end of the
/// source unit.
///
/// The scanner takes `text` to be in UTF-8, and `text` need not be well formed: the
/// scanner does not check it. Inside a line comment or a documentation line comment,
/// the scanner takes every byte but a line feed and a carriage return as part of the
/// comment, so such a comment can hold bytes that are part of no character. Elsewhere,
/// a byte that is not an ASCII character is so far part of no lexeme that the scanner
/// scans: such a byte ends a run of horizontal whitespace and an identifier, and the
/// function returns `false` for a text that begins with such a byte.
///
/// Returns `true` when `text` begins with a lexeme that the scanner scans, and then
/// stores that lexeme in `outLexeme`. Returns `false` when `text` is empty or begins
/// with no such lexeme, and then leaves `outLexeme` as it was.
///
bool tryScanLexeme(UnownedStringSlice text, ScannedLexeme& outLexeme);

} // namespace SlangRemastered
