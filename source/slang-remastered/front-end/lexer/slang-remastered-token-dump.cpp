// slang-remastered-token-dump.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-token-dump.h"

namespace SlangRemastered
{

void appendQuotedSpelling(StringBuilder& builder, UnownedStringSlice spelling)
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
    case OperatorFixity::Prefix:
        return "prefix";
    case OperatorFixity::Infix:
        return "infix";
    case OperatorFixity::Postfix:
        return "postfix";
    default:
        return nullptr;
    }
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
        if (token.hasFlag(TokenFlag::AfterSpace))
            builder.append(" after-space");
        if (token.hasFlag(TokenFlag::BeforeSpace))
            builder.append(" before-space");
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
