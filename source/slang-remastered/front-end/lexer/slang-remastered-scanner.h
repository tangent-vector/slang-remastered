// slang-remastered-scanner.h
#pragma once

///
/// This file declares the scanner of the remastered front end: the part of the lexer
/// that reads one lexeme from the start of a text. `lexer.md` describes the lexer.
///

#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-source-loc.h"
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

/// The number of errors that a diagnostic sink can hold before the scanner stops
/// reporting to it.
///
inline constexpr int kScannerErrorLimit = 100;

/// Read the lexeme at the start of a text.
///
/// The lexical grammar of the specification, in `spec/specification/lexical.md`, says
/// which lexeme a text begins with. The scanner reads a lexeme of each lexeme kind that
/// the schema `lexeme-defs.lua` defines, and of no other kind.
///
/// A text can also begin with a character that begins no lexeme of the grammar, or with
/// bytes that are not the UTF-8 encoding of a character. The scanner reads that
/// character, or those bytes, as a lexeme of the kind `LexemeKind::Invalid`, and it
/// reports an error to `sink`. Every text that is not empty therefore begins with a
/// lexeme that the scanner reads.
///
/// `text` must not be empty. The scanner reads nothing outside `text`, so the lexeme
/// ends where `text` ends at the latest, whatever follows `text` in memory.
///
/// `textLoc` is the source location of the first byte of `text`. The scanner gives a
/// diagnostic about a byte of `text` the source location of that byte.
///
/// The scanner reports nothing to a sink that holds more than `kScannerErrorLimit`
/// errors, whatever reported those errors, so that a text which is not source code does
/// not fill the sink.
///
ScannedLexeme scanLexeme(
    Slang::UnownedStringSlice text,
    Slang::SourceLoc textLoc,
    Slang::DiagnosticSink* sink);

} // namespace SlangRemastered
