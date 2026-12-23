// slang-remastered-bracket-matching.h
#pragma once

///
/// This file declares bracket matching, the phase of the lexer that pairs up the brackets
/// of a source unit. `lexer.md` describes the lexer and its phases.
///

#include "slang-remastered/front-end/lexer/slang-remastered-token.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// Match the brackets of a list of tokens.
///
/// The sections "Angle Brackets" and "Brackets" of the chapter on lexical structure of
/// the specification define the result. The function changes `tokenList` in three ways:
///
/// - It decides which `<` and `>` operators are angle brackets, and gives each of those
///   the kind `OpenAngleBracket` or `CloseAngleBracket`. To that end it splits a token
///   that begins with `>`, such as `>>`, where the `>` closes an angle bracket, so the
///   list can have more tokens after the call than before.
/// - It sets `matchingBrackets`, which pairs each opening bracket with the closing
///   bracket that matches it.
/// - It sets `bracketDepths`.
///
/// The function reports an error to `sink`, which must not be null, for each closing
/// bracket that matches no opening bracket, and for each opening bracket that is never
/// closed, unless `shouldReportLexicalDiagnosticTo` is false for `sink`. Such a bracket
/// has no match, and it does not count toward the depth of a token. An angle bracket
/// without a match is an operator again.
///
/// The flags of each token of `tokenList` must describe the space around the token, as
/// `TokenFlag` defines them, and the records of the tokens must be records of `pool`.
/// The function reads neither `matchingBrackets` nor `bracketDepths`, and replaces
/// both.
///
void matchBrackets(TokenList& tokenList, TokenPool& pool, DiagnosticSink* sink);

} // namespace SlangRemastered
