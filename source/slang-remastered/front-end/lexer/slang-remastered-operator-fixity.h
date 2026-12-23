// slang-remastered-operator-fixity.h
#pragma once

///
/// This file declares the assignment of operator fixity, the phase of the lexer that
/// decides, for each operator token, whether it is a prefix, an infix, or a postfix
/// operator. `lexer.md` describes the lexer and its phases.
///

#include "slang-remastered/front-end/lexer/slang-remastered-token.h"
#include "slang-remastered/front-end/slang-remastered-diagnostic-names.h"

namespace SlangRemastered
{

/// Give each operator token of a list of tokens its fixity.
///
/// The section "Operator Fixity" of the chapter on lexical structure of the specification
/// defines the result. The function sets `Token::fixity` on each token whose kind is in
/// the lexeme class `Operator`, and leaves it as `OperatorFixity::None` on every other
/// token. It reports an error to `sink` for each run of more than one operator token
/// that is infix.
///
/// The function must run after `matchBrackets`, because an angle bracket is not an
/// operator, and because a bracket beside an operator bears on the fixity of the
/// operator.
///
void assignOperatorFixity(TokenList& tokenList, DiagnosticSink* sink);

} // namespace SlangRemastered
