// slang-remastered-lexer.h
#pragma once

///
/// This file declares the lexer of the remastered front end, which turns a source unit
/// into the list of its tokens. `lexer.md` describes the lexer and its parts.
///

#include "slang-remastered/front-end/lexer/slang-remastered-source-unit.h"
#include "slang-remastered/front-end/lexer/slang-remastered-token.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// Lex a source unit into the list of its tokens.
///
/// The chapter on lexical structure of the specification, `spec/specification/lexical.md`,
/// defines the result. The function carries out every phase of lexical processing that
/// the chapter lists:
///
/// - It sets the line starts of the source file of `sourceUnit`, so that the source
///   manager reports the line and the column of a source location by the line breaks
///   that the specification defines.
/// - It divides the source unit into lexemes, and gives each token its leading and its
///   trailing trivia, and the flags that describe the space around it.
/// - It matches brackets, which decides which `<` and `>` are angle brackets, and sets
///   `matchingBrackets` and `bracketDepths`.
/// - It gives each operator token a fixity.
///
/// The function always returns a list that ends with a token of the kind
/// `LexemeKind::EndOfSourceUnit`, and the list covers the whole source unit: the
/// concatenation of the spellings of the lexemes of the list is the text of the source
/// unit, whatever that text is, including a text with bytes that are not well-formed
/// UTF-8.
///
/// The function reports each lexical error to `sink`, which must not be null, and goes
/// on. It reports no lexical diagnostic to a sink for which
/// `shouldReportLexicalDiagnosticTo` is false, which is a sink that holds more than 100
/// errors, so a source unit can have errors that the function does not report. A lexeme
/// with an error in its form is malformed whether or not the function reported the
/// error.
///
/// `sourceUnit` must have a source view, and its code blocks must be as
/// `SourceUnit::codeBlocks` requires. `pool` creates and owns the records of the tokens,
/// so the list is valid for as long as `pool`.
///
TokenList lexSourceUnit(const SourceUnit& sourceUnit, TokenPool& pool, DiagnosticSink* sink);

} // namespace SlangRemastered
