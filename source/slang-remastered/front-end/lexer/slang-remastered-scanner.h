// slang-remastered-scanner.h
#pragma once

///
/// This file declares the scanner of the remastered front end: the part of the lexer
/// that reads one lexeme from the start of a text. `lexer.md` describes the lexer.
///

#include "core/slang-string.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"

namespace SlangRemastered
{

/// A lexeme that the scanner has read from the start of a text.
///
struct ScannedLexeme
{
    /// The kind of the lexeme.
    ///
    LexemeKind kind;

    /// The spelling of the lexeme: the characters of the text that make up the lexeme.
    ///
    /// The spelling is a part of the text that the scanner read the lexeme from, and it
    /// begins where that text begins. It is never empty.
    ///
    Slang::UnownedStringSlice spelling;
};

/// Read the lexeme at the start of a text, if the text begins with a lexeme.
///
/// The lexical grammar of the specification, in `spec/specification/lexical.md`, says
/// which lexeme a text begins with. The scanner reads a lexeme of each lexeme kind that
/// the schema `lexeme-defs.lua` defines, and of no other kind.
///
/// `text` is in the UTF-8 encoding. The scanner reads nothing outside `text`, so the
/// lexeme ends where `text` ends at the latest, whatever follows `text` in memory.
///
/// Returns `true` when `text` begins with a lexeme that the scanner reads, and then
/// stores that lexeme in `outLexeme`. Returns `false` when `text` is empty or begins
/// with no such lexeme, and then leaves `outLexeme` as it was.
///
bool tryScanLexeme(Slang::UnownedStringSlice text, ScannedLexeme& outLexeme);

} // namespace SlangRemastered
