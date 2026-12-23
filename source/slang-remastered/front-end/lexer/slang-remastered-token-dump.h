// slang-remastered-token-dump.h
#pragma once

///
/// This file declares the token dump of the remastered front end: a rendering of a list
/// of tokens as text, for a person who is debugging the lexer.
///

#include "slang-remastered/front-end/lexer/slang-remastered-token.h"

namespace SlangRemastered
{

/// What a token dump shows besides the tokens themselves.
///
struct TokenDumpOptions
{
    /// Does the dump show the leading and the trailing trivia of each token?
    ///
    bool shouldShowTrivia = false;
};

/// Append a dump of `tokenList` to `builder`.
///
/// The dump has one line for each token, which shows the following, in this order:
///
/// - The index of the token in the list, after a `#`
/// - The line and the column at which the token begins, as `sourceManager` reports them
/// - The name of the kind of the token
/// - The spelling of the token, between quotation marks. A quotation mark and a backslash
///   have a backslash before them. A line feed, a carriage return and a horizontal tab
///   are written as `\n`, `\r` and `\t`, and any other byte outside printable ASCII as
///   `\x` and two hexadecimal digits.
/// - `malformed`, when the token is malformed
/// - A word for each of its flags: `preceded-by-space`, `followed-by-space`,
///   `first-on-line`, `last-on-line`
/// - Its fixity, when it has one: `prefix`, `infix`, or `postfix`
/// - Its depth, as `depth=` and a number
/// - The index of the bracket that it matches, when it has one, as `match=#` and a number
///
/// With `TokenDumpOptions::shouldShowTrivia`, a line for each trivia lexeme of a token
/// comes before the line of the token, for its leading trivia, or after that line, for
/// its trailing trivia. Such a line is indented, and shows `leading` or `trailing`, the
/// name of the kind of the lexeme, and its spelling.
///
/// `tokenList` must be a list that `lexSourceUnit` returned, and `sourceManager` must be
/// the source manager of the source unit that the list was made from.
///
void dumpTokens(
    const TokenList& tokenList,
    SourceManager* sourceManager,
    const TokenDumpOptions& options,
    StringBuilder& builder);

} // namespace SlangRemastered
