// slang-remastered-operator-fixity.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-operator-fixity.h"

#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Operator Fixity
//
// This file implements `assignOperatorFixity`, which decides for each operator token
// whether it is a prefix, an infix, or a postfix operator.
//
// The language decides the fixity of an operator from the space around it, so that the
// parser never has to guess: `a - b` and `a-b` subtract, and in `a -b` the `-` negates
// `b`. Operator tokens that stand together, with no trivia between them, form a *run*,
// such as the `!!` of `!!x`, and the tokens of a run all take the fixity that the space
// around the run gives it. We walk the list of tokens, find each run, and give its
// tokens their fixity. The section "Operator Fixity" of the chapter on lexical structure
// states the rules.
//

namespace SlangRemastered
{

/// Is `token` an operator token?
///
static bool isOperator(const Token& token)
{
    return LexemeClasses::kOperator.contains(token.getKind());
}

/// Is `kind` the kind of a `,`, a `;` or a `:`?
///
/// The section "Operator Fixity" of the chapter on lexical structure names the three as
/// the punctuation that separates an operator beside it from what is on its other side,
/// as space does. The chapter records that whether `=` and `?` should separate as well is
/// undecided, so this function follows the chapter, and not a rule of its own.
///
static bool isSeparatingPunctuation(LexemeKind kind)
{
    switch (kind)
    {
    case LexemeKind::Comma:
    case LexemeKind::Semicolon:
    case LexemeKind::Colon:
        return true;
    default:
        return false;
    }
}

/// Is the run of operator tokens of `tokens` that begins at `runBeginIndex` separated on
/// the left?
///
static bool isRunSeparatedOnLeft(const List<Token>& tokens, TokenIndex runBeginIndex)
{
    // A run is separated on the left when its first token is preceded by space, or when
    // the token before it is an opening bracket, a `,`, a `;` or a `:`. The first token
    // of the list is preceded by space, as `assignOperatorFixity` requires, so a run that
    // is not preceded by space has a token before it.
    //
    if (tokens[runBeginIndex].hasFlag(TokenFlag::PrecededBySpace))
        return true;
    const LexemeKind kindBefore = tokens[runBeginIndex - 1].getKind();
    if (LexemeClasses::kOpeningBracket.contains(kindBefore))
        return true;
    return isSeparatingPunctuation(kindBefore);
}

/// Is the run of operator tokens of `tokens` that ends before `runEndIndex` separated on
/// the right?
///
static bool isRunSeparatedOnRight(const List<Token>& tokens, TokenIndex runEndIndex)
{
    // A run is separated on the right when its last token is followed by space, or when
    // the token after it is a closing bracket, a `,`, a `;` or a `:`. The last token of
    // the list is the end-of-source-unit token, as `assignOperatorFixity` requires, and
    // it is no operator, so every run has a token after it.
    //
    if (tokens[runEndIndex - 1].hasFlag(TokenFlag::FollowedBySpace))
        return true;
    const LexemeKind kindAfter = tokens[runEndIndex].getKind();
    if (LexemeClasses::kClosingBracket.contains(kindAfter))
        return true;
    return isSeparatingPunctuation(kindAfter);
}

/// Get the fixity of the run of operator tokens of `tokens` from `runBeginIndex` up to,
/// but not including, `runEndIndex`.
///
static OperatorFixity getRunFixity(
    const List<Token>& tokens,
    TokenIndex runBeginIndex,
    TokenIndex runEndIndex)
{
    const bool isSeparatedOnLeft = isRunSeparatedOnLeft(tokens, runBeginIndex);
    const bool isSeparatedOnRight = isRunSeparatedOnRight(tokens, runEndIndex);

    // A run that is separated on one side only belongs to the operand on its other side:
    // it is prefix when the operand follows it, and postfix when the operand precedes it.
    //
    if (isSeparatedOnLeft && !isSeparatedOnRight)
        return OperatorFixity::Prefix;
    if (!isSeparatedOnLeft && isSeparatedOnRight)
        return OperatorFixity::Postfix;

    // A run that touches the operand before it and has a `.` as the next token is
    // postfix, so that a member can be accessed on the result of a postfix operator, as
    // in `a!.b`. When space stands between the run and the `.`, the run is separated on
    // the right and is postfix already, so we need not ask whether the `.` follows
    // directly.
    //
    if (!isSeparatedOnLeft && tokens[runEndIndex].getKind() == LexemeKind::Dot)
        return OperatorFixity::Postfix;

    // A run that is separated on both sides, or on neither, stands between two operands.
    //
    return OperatorFixity::Infix;
}

/// Report the infix run of more than one operator token of `tokens` from `runBeginIndex`
/// up to, but not including, `runEndIndex`, unless `sink` takes no more lexical
/// diagnostics.
///
static void reportInfixRun(
    const List<Token>& tokens,
    TokenIndex runBeginIndex,
    TokenIndex runEndIndex,
    DiagnosticSink* sink)
{
    if (!shouldReportLexicalDiagnosticTo(sink))
        return;

    StringBuilder operatorsText;
    for (TokenIndex tokenIndex = runBeginIndex; tokenIndex < runEndIndex; ++tokenIndex)
        operatorsText.append(tokens[tokenIndex].getSpelling());

    const SourceRange runRange(
        tokens[runBeginIndex].getRange().begin,
        tokens[runEndIndex - 1].getRange().end);
    sink->diagnose(Diagnostics::InfixOperatorRun{
        .operators = operatorsText.produceString(),
        .location = runRange});
}

void assignOperatorFixity(TokenList& tokenList, DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(sink);
    List<Token>& tokens = tokenList.tokens;
    const TokenIndex tokenCount = tokens.getCount();

    // The two functions that look at the token beside a run rely on these requirements
    // for the token to exist.
    //
    SLANG_RELEASE_ASSERT(tokenCount > 0);
    SLANG_RELEASE_ASSERT(tokens[0].hasFlag(TokenFlag::PrecededBySpace));
    SLANG_RELEASE_ASSERT(tokens[tokenCount - 1].getKind() == LexemeKind::EndOfSourceUnit);

    TokenIndex runBeginIndex = 0;
    while (runBeginIndex < tokenCount)
    {
        if (!isOperator(tokens[runBeginIndex]))
        {
            ++runBeginIndex;
            continue;
        }

        // A run extends over the operator tokens that follow its first token directly:
        // each of them is not preceded by space.
        //
        TokenIndex runEndIndex = runBeginIndex + 1;
        while (runEndIndex < tokenCount)
        {
            const Token& token = tokens[runEndIndex];
            if (!isOperator(token))
                break;
            if (token.hasFlag(TokenFlag::PrecededBySpace))
                break;
            ++runEndIndex;
        }

        const OperatorFixity fixity = getRunFixity(tokens, runBeginIndex, runEndIndex);
        for (TokenIndex tokenIndex = runBeginIndex; tokenIndex < runEndIndex; ++tokenIndex)
            tokens[tokenIndex].fixity = fixity;

        // A run of prefix operators applies them one after another, and so does a run of
        // postfix operators. Two infix operators cannot apply to the same two operands,
        // so an infix run of more than one token is an error. It arises where an infix
        // operator touches a prefix one, as in `a*-b`.
        //
        const bool isRunOfSeveralTokens = runEndIndex - runBeginIndex > 1;
        if (fixity == OperatorFixity::Infix && isRunOfSeveralTokens)
            reportInfixRun(tokens, runBeginIndex, runEndIndex, sink);

        runBeginIndex = runEndIndex;
    }
}

} // namespace SlangRemastered
