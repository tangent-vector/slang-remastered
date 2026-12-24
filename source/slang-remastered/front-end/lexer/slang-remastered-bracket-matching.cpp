// slang-remastered-bracket-matching.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-bracket-matching.h"

#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Bracket Matching
//
// This file implements `BracketMatcher`, which pairs up the brackets of the tokens of a
// source unit: `(` with `)`, `[` with `]`, `{` with `}`, and an opening angle bracket
// with a closing one.
//
// The section "Brackets" of the chapter on lexical structure defines two relations that
// this file keeps apart. A closing bracket *corresponds* to every opening bracket of its
// own shape, and it *matches* the one opening bracket that it is paired with.
//
// The scanner cannot tell an angle bracket from a comparison operator, so it scans every
// `<` and `>` as an operator. The specification decides which is which from the space
// around a token, and in two cases from the brackets that are open at the token.
// Matching therefore has to classify the tokens as it goes. We work in two passes:
//
// - The first pass takes the tokens in order, as the client adds them, with a stack of
//   the opening brackets that are still open. It classifies each `<` and each `>`, and
//   pairs each closing bracket with an opening bracket from the stack.
// - The second pass, which `finish` runs, computes the depth of each token from the
//   pairs.
//
// The depths need a pass of their own because the depth of a token counts only the
// pairs that the token is inside, and whether an opening bracket has a match is not
// known until the first pass reaches its closing bracket, or the end of the tokens.
//
// Where two closing angle brackets stand together, as in `A<B<int>>`, the scanner scans
// them as the one operator `>>`. The first pass never splits a token. The client asks
// `doesBeginWithClosingAngleBracketAndMore` about each operator before it adds the
// operator, and adds a `>` alone where the answer is yes, so every closing angle
// bracket reaches the first pass as a `>`.
//

namespace SlangRemastered
{

BracketMatcher::BracketMatcher(TokenPool& pool, DiagnosticSink* sink)
    : m_pool(pool), m_sink(sink)
{
    SLANG_RELEASE_ASSERT(sink);
}

BracketMatcher::BracketShape BracketMatcher::getBracketShape(LexemeKind bracketKind)
{
    switch (bracketKind)
    {
    case LexemeKind::OpenParenthesis:
    case LexemeKind::CloseParenthesis:
        return BracketShape::Parenthesis;
    case LexemeKind::OpenSquareBracket:
    case LexemeKind::CloseSquareBracket:
        return BracketShape::SquareBracket;
    case LexemeKind::OpenCurlyBrace:
    case LexemeKind::CloseCurlyBrace:
        return BracketShape::CurlyBrace;
    case LexemeKind::OpenAngleBracket:
    case LexemeKind::CloseAngleBracket:
        return BracketShape::AngleBracket;
    default:
        SLANG_UNEXPECTED("a lexeme kind that is not a bracket");
    }
}

void BracketMatcher::addToken(Token token)
{
    switch (token.getKind())
    {
    case LexemeKind::LessThan:
        if (isOpeningAngleBracket(token))
            token = withKind(token, LexemeKind::OpenAngleBracket);
        break;

    case LexemeKind::GreaterThan:
        if (isClosingAngleBracket(token))
            token = withKind(token, LexemeKind::CloseAngleBracket);
        break;

    default:
        // A longer operator that begins with `>` holds no bracket: the client adds a `>`
        // alone in place of an operator that begins with a closing angle bracket.
        //
        SLANG_ASSERT(!doesBeginWithClosingAngleBracketAndMore(token.getKind(), token.flags));
        break;
    }
    appendToken(token);
}

/// Compute the depth of each token of `tokens` from `matchingBrackets`.
///
static void computeBracketDepths(
    const List<Token>& tokens,
    const List<TokenIndex>& matchingBrackets,
    List<uint32_t>& outBracketDepths)
{
    // The depth of a token is the number of matched pairs of brackets that the token is
    // inside. A bracket is not inside its own pair, so an opening bracket and the closing
    // bracket that matches it have the same depth. A bracket without a match encloses
    // nothing, so it changes the depth of no token.
    //
    const Index tokenCount = tokens.getCount();
    outBracketDepths.setCount(tokenCount);
    uint32_t depth = 0;
    for (TokenIndex tokenIndex = 0; tokenIndex < tokenCount; ++tokenIndex)
    {
        // A token that matches nothing is no bracket of a pair.
        //
        const TokenIndex matchingIndex = matchingBrackets[tokenIndex];
        if (matchingIndex == kNoToken)
        {
            outBracketDepths[tokenIndex] = depth;
            continue;
        }

        // A matched bracket is an opening bracket when its match comes after it, and a
        // closing bracket otherwise.
        //
        const bool isOpeningBracket = matchingIndex > tokenIndex;
        if (!isOpeningBracket)
            --depth;
        outBracketDepths[tokenIndex] = depth;
        if (isOpeningBracket)
            ++depth;
    }
}

void BracketMatcher::finish(TokenList& outTokenList)
{
    // A bracket that is still open after the last token has no match.
    //
    for (const TokenIndex openBracketIndex : m_openBracketIndices)
        rejectBracketWithoutMatch(openBracketIndex);
    m_openBracketIndices.clear();

    outTokenList.tokens = _Move(m_tokens);
    outTokenList.matchingBrackets = _Move(m_matchingBrackets);
    computeBracketDepths(
        outTokenList.tokens,
        outTokenList.matchingBrackets,
        outTokenList.bracketDepths);
}

Token BracketMatcher::withKind(Token token, LexemeKind kind)
{
    // We change the kind only of a `<` or a `>`, and the lexer finds no error in the
    // form of either, so there is no malformedness to carry over to the new lexeme
    // record.
    //
    SLANG_RELEASE_ASSERT(!token.isMalformed());
    const TokenRecord* record = token.record;
    token.record = m_pool.createTokenRecord(
        m_pool.getLexemeRecord(kind, token.getSpelling()),
        record->getLeadingTrivia(),
        record->getTrailingTrivia());
    return token;
}

bool BracketMatcher::isInnermostOpenBracketAngle() const
{
    if (m_openBracketIndices.getCount() == 0)
        return false;
    return m_tokens[m_openBracketIndices.getLast()].getKind() == LexemeKind::OpenAngleBracket;
}

bool BracketMatcher::isOpeningAngleBracket(const Token& token)
{
    // An opening angle bracket touches what it encloses, where a comparison operator
    // by convention has space on both sides. A `<` that is not followed by space is
    // therefore an opening angle bracket.
    //
    if (!token.hasFlag(TokenFlag::FollowedBySpace))
        return true;

    // A list in angle brackets can span lines, with a line break directly after the
    // `<`. A line break counts as space, so such a `<` needs a rule of its own: a `<`
    // that is the last token on its line is an opening angle bracket when it is not
    // preceded by space.
    //
    if (token.hasFlag(TokenFlag::PrecededBySpace))
        return false;
    return token.hasFlag(TokenFlag::LastOnLine);
}

bool BracketMatcher::isClosingAngleBracket(const Token& token) const
{
    // A closing angle bracket touches what it encloses, so a `>` that is not preceded
    // by space is a closing angle bracket.
    //
    if (!token.hasFlag(TokenFlag::PrecededBySpace))
        return true;

    // A list in angle brackets can span lines, with its `>` at the start of a line. A
    // `>` that is the first token on its line is a closing angle bracket when the
    // innermost open bracket is an angle bracket.
    //
    if (!token.hasFlag(TokenFlag::FirstOnLine))
        return false;
    return isInnermostOpenBracketAngle();
}

bool BracketMatcher::doesBeginWithClosingAngleBracketAndMore(
    LexemeKind operatorKind,
    TokenFlags flagsBeforeToken) const
{
    // The scanner takes the longest lexeme, so it scans `>>`, `>=` and `>>=` where a
    // closing angle bracket stands directly before another `>` or before an `=`. No
    // token of another kind has more characters after a `>` that it begins with.
    //
    switch (operatorKind)
    {
    case LexemeKind::GreaterThanEquals:
    case LexemeKind::GreaterThanGreaterThan:
    case LexemeKind::GreaterThanGreaterThanEquals:
        break;
    default:
        return false;
    }

    // Each of the three is also an operator of its own, so the specification makes
    // its first `>` a closing angle bracket only when the innermost open bracket is
    // an angle bracket. The `>` also has to stand where a closing angle bracket can:
    // not preceded by space, or first on its line.
    //
    if (!isInnermostOpenBracketAngle())
        return false;
    if ((flagsBeforeToken & TokenFlag::PrecededBySpace) == 0)
        return true;
    return (flagsBeforeToken & TokenFlag::FirstOnLine) != 0;
}

void BracketMatcher::appendToken(const Token& token)
{
    const TokenIndex tokenIndex = m_tokens.getCount();
    m_tokens.add(token);
    m_matchingBrackets.add(kNoToken);

    const LexemeKind kind = token.getKind();
    if (LexemeClasses::kOpeningBracket.contains(kind))
    {
        m_openBracketIndices.add(tokenIndex);
        ++getOpenBracketCount(getBracketShape(kind));
    }
    else if (LexemeClasses::kClosingBracket.contains(kind))
    {
        closeBracket(tokenIndex);
    }
}

TokenIndex BracketMatcher::popInnermostOpenBracket()
{
    const TokenIndex openBracketIndex = m_openBracketIndices.getLast();
    m_openBracketIndices.removeLast();
    --getOpenBracketCount(getBracketShape(m_tokens[openBracketIndex].getKind()));
    return openBracketIndex;
}

void BracketMatcher::closeBracket(TokenIndex closingBracketIndex)
{
    // The section "Matching" of the chapter says which opening bracket a closing
    // bracket matches: the innermost open bracket that it corresponds to. A closing
    // bracket that corresponds to no open bracket matches nothing. The count of the
    // open brackets of its shape tells us so without a walk down the stack, which
    // could otherwise take as long as the stack is deep for each such bracket.
    //
    const BracketShape shape = getBracketShape(m_tokens[closingBracketIndex].getKind());
    if (getOpenBracketCount(shape) == 0)
    {
        rejectBracketWithoutMatch(closingBracketIndex);
        return;
    }

    // In a well-formed source unit, the innermost open bracket is the one that the
    // closing bracket matches. Where other brackets are open inside the one that it
    // matches, the specification leaves those without a match: the programmer most
    // plausibly forgot to close them. Each open bracket that we pass is removed from
    // the stack for good, so the walk takes time in proportion to the brackets of
    // the source unit, and not to the depth of the stack at each closing bracket.
    //
    for (;;)
    {
        const TokenIndex openBracketIndex = popInnermostOpenBracket();
        if (getBracketShape(m_tokens[openBracketIndex].getKind()) != shape)
        {
            rejectBracketWithoutMatch(openBracketIndex);
            continue;
        }

        m_matchingBrackets[openBracketIndex] = closingBracketIndex;
        m_matchingBrackets[closingBracketIndex] = openBracketIndex;
        return;
    }
}

void BracketMatcher::rejectBracketWithoutMatch(TokenIndex tokenIndex)
{
    // An angle bracket without a match is most often a comparison operator that the
    // programmer wrote without space around it. The specification makes such a token
    // an operator again for the phases that follow, and its error has a message of
    // its own, which says how the two are told apart.
    //
    Token& token = m_tokens[tokenIndex];
    const LexemeKind kind = token.getKind();
    const bool shouldReport = shouldReportLexicalDiagnosticTo(m_sink);
    if (getBracketShape(kind) == BracketShape::AngleBracket)
    {
        if (shouldReport)
        {
            m_sink->diagnose(Diagnostics::UnmatchedAngleBracket{
                .bracket = token.getSpelling(),
                .location = token.getRange()});
        }
        LexemeKind operatorKind = LexemeKind::GreaterThan;
        if (kind == LexemeKind::OpenAngleBracket)
            operatorKind = LexemeKind::LessThan;
        token = withKind(token, operatorKind);
        return;
    }

    // Any other bracket stays a bracket, without a match.
    //
    if (!shouldReport)
        return;
    if (LexemeClasses::kOpeningBracket.contains(kind))
    {
        m_sink->diagnose(Diagnostics::UnclosedBracket{
            .bracket = token.getSpelling(),
            .location = token.getRange()});
        return;
    }
    m_sink->diagnose(Diagnostics::UnmatchedClosingBracket{
        .bracket = token.getSpelling(),
        .location = token.getRange()});
}

} // namespace SlangRemastered
