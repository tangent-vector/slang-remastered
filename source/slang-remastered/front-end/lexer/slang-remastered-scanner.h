// slang-remastered-scanner.h
#pragma once

///
/// This file declares the scanner of the remastered front end: the part of the lexer
/// that scans the lexeme at the start of a text. `lexer.md` describes the lexer, and
/// defines the terms *source unit*, *lexeme*, *lexeme kind*, *spelling* and *scan*.
///

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "slang-remastered/front-end/slang-remastered-core-names.h"
#include "slang-remastered/front-end/slang-remastered-diagnostic-names.h"
#include "slang-remastered/front-end/slang-remastered-source-loc-names.h"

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

    /// Is the lexeme malformed?
    ///
    /// A lexeme is *malformed* when the scanner reported an error about it, or would have
    /// reported one to a sink that still takes lexical diagnostics. The spelling of a
    /// malformed literal need not have the form of a literal, so code that computes the
    /// value of a literal must not rely on that form.
    ///
    bool isMalformed = false;
};

/// Scan the lexeme at the start of a text.
///
/// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
/// says which lexeme a text begins with. The scanner scans that lexeme for every kind
/// of lexeme but two:
///
/// - It scans no language directive. A language directive begins only at one place of a
///   source unit, which a caller finds with `findLanguageDirectiveLine`, and a caller
///   scans it with `scanLanguageDirective`. `scanLexeme` treats every `#` as an error.
/// - It scans no angle bracket. It scans each `<` and `>` as an operator, and bracket
///   matching later decides which of them are angle brackets.
///
/// The scanner is total: every text that is not empty begins with a lexeme. Where the
/// text begins with a character that begins no lexeme of the lexical grammar, the
/// scanner reports an error and scans a lexeme of the kind `LexemeKind::Invalid`, which
/// holds that character.
///
/// `text` must not be empty. The scanner treats `text` as the rest of a source unit, or
/// of a code block of a source unit: the end of `text` ends every lexeme, and the
/// scanner examines no byte outside `text`. `textLoc` is the source location of the
/// first byte of `text`, from which the scanner computes the location of each
/// diagnostic.
///
/// The scanner takes `text` to be in the UTF-8 encoding. It reports no error for bytes
/// that are not well-formed UTF-8, because `lexSourceUnit` reports those for a whole
/// source unit before it scans. Such bytes are part of the comment or the text literal
/// that they are inside, and outside those lexemes they make an `Invalid` lexeme.
///
/// The scanner reports each diagnostic to `sink`, which must not be null, unless
/// `shouldReportLexicalDiagnosticTo` is false for `sink`.
///
ScannedLexeme scanLexeme(UnownedStringSlice text, SourceLoc textLoc, DiagnosticSink* sink);

/// Scan the language directive at the start of a text.
///
/// `text` must begin with the characters `#language`, and a caller passes the text that
/// begins at the language-directive line of a source unit. The lexeme extends from the
/// `#` to the end of the last word of the directive. The function reports an error when
/// the directive does not consist of the words `slang` and `remastered`, and when
/// anything but horizontal whitespace and a line comment follows the directive on its
/// line. `textLoc` and `sink` are as for `scanLexeme`.
///
ScannedLexeme scanLanguageDirective(
    UnownedStringSlice text,
    SourceLoc textLoc,
    DiagnosticSink* sink);

/// Should the lexer report another diagnostic about the text of a source unit to `sink`?
///
/// A text that is not source code, such as a binary file, can hold an error in almost
/// every byte. The lexer therefore stops reporting diagnostics about the text of a source
/// unit to a sink that holds more than 100 errors, whatever reported those errors.
///
bool shouldReportLexicalDiagnosticTo(DiagnosticSink* sink);

} // namespace SlangRemastered
