// slang-remastered-token-dump.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-token-dump.h"

//
// This file implements `dumpTokens`. A dump is one line of text for each token, which
// `dumpTokens` puts together from the parts that the documentation of the function
// lists, so the file has a function for each part that is more than an `append`.
//

namespace SlangRemastered
{

/// Append `spelling` to `builder`, between quotation marks, as text that shows every
/// byte of the spelling in printable ASCII.
///
/// A quotation mark and a backslash get a backslash before them. A line feed, a carriage
/// return and a horizontal tab are written as `\n`, `\r` and `\t`. Any other byte outside
/// printable ASCII is written as `\x` and two hexadecimal digits.
///
static void appendQuotedSpelling(StringBuilder& builder, UnownedStringSlice spelling)
{
    static const char kHexadecimalDigits[] = "0123456789ABCDEF";
    builder.appendChar('"');
    for (const char byte : spelling)
    {
        switch (byte)
        {
        case '"':
            builder.append("\\\"");
            continue;
        case '\\':
            builder.append("\\\\");
            continue;
        case '\n':
            builder.append("\\n");
            continue;
        case '\r':
            builder.append("\\r");
            continue;
        case '\t':
            builder.append("\\t");
            continue;
        default:
            break;
        }

        if (byte >= 0x20 && byte <= 0x7E)
        {
            builder.appendChar(byte);
            continue;
        }
        builder.append("\\x");
        builder.appendChar(kHexadecimalDigits[uint8_t(byte) >> 4]);
        builder.appendChar(kHexadecimalDigits[uint8_t(byte) & 0xF]);
    }
    builder.appendChar('"');
}

/// Append the lines for the trivia lexemes of `triviaList`, each of which begins with
/// `label`.
///
static void appendTriviaLines(
    StringBuilder& builder,
    const TriviaList& triviaList,
    const char* label)
{
    for (const Lexeme trivia : triviaList)
    {
        builder.append("    ");
        builder.append(label);
        builder.appendChar(' ');
        builder.append(getLexemeKindName(trivia.getKind()));
        builder.appendChar(' ');
        appendQuotedSpelling(builder, trivia.getSpelling());
        builder.appendChar('\n');
    }
}

/// Get the word by which a dump shows `fixity`, or null for `OperatorFixity::None`.
///
static const char* getFixityWord(OperatorFixity fixity)
{
    switch (fixity)
    {
    case OperatorFixity::None:
        return nullptr;
    case OperatorFixity::Prefix:
        return "prefix";
    case OperatorFixity::Infix:
        return "infix";
    case OperatorFixity::Postfix:
        return "postfix";
    }
    SLANG_UNEXPECTED("a value that is not an operator fixity");
}

void dumpTokens(
    const TokenList& tokenList,
    SourceManager* sourceManager,
    const TokenDumpOptions& options,
    StringBuilder& builder)
{
    const TokenIndex tokenCount = tokenList.tokens.getCount();
    for (TokenIndex tokenIndex = 0; tokenIndex < tokenCount; ++tokenIndex)
    {
        // The lines of a token stand in the order of the source unit: the leading
        // trivia, the token, and the trailing trivia.
        //
        const Token& token = tokenList.tokens[tokenIndex];
        if (options.shouldShowTrivia)
            appendTriviaLines(builder, token.getLeadingTrivia(), "leading");

        const auto humaneLoc = sourceManager->getHumaneLoc(token.loc);
        builder.appendChar('#');
        builder.append(tokenIndex);
        builder.appendChar(' ');
        builder.append(humaneLoc.line);
        builder.appendChar(':');
        builder.append(humaneLoc.column);
        builder.appendChar(' ');
        builder.append(getLexemeKindName(token.getKind()));
        builder.appendChar(' ');
        appendQuotedSpelling(builder, token.getSpelling());

        if (token.isMalformed())
            builder.append(" malformed");
        if (token.hasFlag(TokenFlag::PrecededBySpace))
            builder.append(" preceded-by-space");
        if (token.hasFlag(TokenFlag::FollowedBySpace))
            builder.append(" followed-by-space");
        if (token.hasFlag(TokenFlag::FirstOnLine))
            builder.append(" first-on-line");
        if (token.hasFlag(TokenFlag::LastOnLine))
            builder.append(" last-on-line");
        if (const char* fixityWord = getFixityWord(token.fixity))
        {
            builder.appendChar(' ');
            builder.append(fixityWord);
        }

        builder.append(" depth=");
        builder.append(tokenList.bracketDepths[tokenIndex]);
        const TokenIndex matchingBracketIndex = tokenList.matchingBrackets[tokenIndex];
        if (matchingBracketIndex != kNoToken)
        {
            builder.append(" match=#");
            builder.append(matchingBracketIndex);
        }
        builder.appendChar('\n');

        if (options.shouldShowTrivia)
            appendTriviaLines(builder, token.getTrailingTrivia(), "trailing");
    }
}

} // namespace SlangRemastered
