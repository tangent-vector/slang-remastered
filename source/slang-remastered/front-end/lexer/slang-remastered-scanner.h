// slang-remastered-scanner.h
#pragma once

///
/// This file declares the scanner of the remastered front end: the part of the lexer
/// that scans the lexeme at the start of a text. `lexer.md` describes the lexer, and
/// defines the terms *source unit*, *lexeme*, *lexeme kind*, *spelling* and *scan*.
///

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-source-loc-names.h"

namespace SlangRemastered
{

/// A lexeme that the scanner has scanned from the start of a text.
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

    /// Did the scanner find an error in the form of the lexeme?
    ///
    /// The scanner finds such an error exactly when it reports an error about the lexeme,
    /// or would report one to a sink that still takes lexical diagnostics. `lexer.md`
    /// defines the term *malformed*, which also covers a lexeme that holds bytes that
    /// are not well-formed UTF-8, and the scanner does not look for those.
    ///
    bool isMalformed = false;
};

/// Scan the lexeme at the start of a text.
///
/// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
/// says which lexeme a text begins with, and `scanLexeme` scans that lexeme. It never
/// scans a lexeme of four kinds, and never one of the two kinds of angle bracket:
///
/// - It scans no language directive. A language directive begins only at one place of a
///   source unit, which a caller finds with `findLanguageDirectiveLine`, and a caller
///   scans it with `scanLanguageDirective`. `scanLexeme` treats every `#` as an error.
/// - It scans no angle bracket. It scans each `<` and `>` as an operator, because which
///   of them are angle brackets depends on the tokens around them.
/// - It scans no document text and no end-of-source-unit token, which are not made of
///   the text of a code block.
///
/// The function is total: every text that is not empty begins with a lexeme. Where the
/// text begins with no lexeme of the lexical grammar, the function reports an error and
/// scans an *invalid token*, a lexeme of the kind `LexemeKind::Invalid`. An invalid token
/// holds one character, or the bytes of one sequence that is the encoding of no
/// character, or a `#` together with the identifier that follows it directly.
///
/// `text` must not be empty. The function treats `text` as the rest of a source unit, or
/// of a code block of a source unit: the end of `text` ends every lexeme, and the
/// function examines no byte outside `text`. `textLoc` is the source location of the
/// first byte of `text`, from which the function computes the location of each
/// diagnostic.
///
/// The function takes `text` to be in the UTF-8 encoding, and it reports no error for
/// bytes that are not well-formed UTF-8: a caller that wants such bytes reported has to
/// find them itself, with `decodeCharacter`. Such bytes are part of the comment or the
/// text literal that they are inside, and outside those lexemes each sequence of them
/// makes an invalid token.
///
/// The function reports each diagnostic to `sink`, which must not be null, unless
/// `shouldReportLexicalDiagnosticTo` is false for `sink`.
///
ScannedLexeme scanLexeme(UnownedStringSlice text, SourceLoc textLoc, DiagnosticSink* sink);

/// Scan the language directive at the start of a text.
///
/// `text` must begin with the characters `#language`, and the function treats it as the
/// rest of a source unit or of a code block, as `scanLexeme` does. The lexeme extends
/// from the `#` to the end of the last word of the directive. The function reports an
/// error when the first two words of the directive are not `slang` and `remastered`, and
/// an error when anything but horizontal whitespace and a line comment follows the
/// second word on its line. `textLoc` and `sink` are as for `scanLexeme`.
///
ScannedLexeme scanLanguageDirective(
    UnownedStringSlice text,
    SourceLoc textLoc,
    DiagnosticSink* sink);

/// Get the length, in bytes, of the line break at the start of `text`.
///
/// Returns 0 when `text` does not begin with a line break. A carriage return with a line
/// feed directly after it is one line break of two bytes, and every other line break is
/// one byte.
///
Index getLineBreakLength(UnownedStringSlice text);

/// Should the lexer report another diagnostic about the text of a source unit to `sink`?
///
/// A text that is not source code, such as a binary file, can hold an error in almost
/// every byte. The lexer therefore stops reporting diagnostics about the text of a source
/// unit to a sink that holds more than 100 errors. The limit is on the errors of the
/// sink, whatever reported them, and not on the errors of one source unit, because the
/// lexer keeps no count of its own from one source unit to the next.
///
bool shouldReportLexicalDiagnosticTo(DiagnosticSink* sink);

} // namespace SlangRemastered
