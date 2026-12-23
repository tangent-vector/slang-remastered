// slang-remastered-bracket-matching.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-bracket-matching.h"

#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Bracket Matching
//
// This file implements `matchBrackets`, which pairs up the brackets of a list of tokens:
// `(` with `)`, `[` with `]`, `{` with `}`, and an opening angle bracket with a closing
// one.
//
// The scanner cannot tell an angle bracket from a comparison operator, so it scans every
// `<` and `>` as an operator, and where two closing angle brackets stand together, as in
// `A<B<int>>`, it scans them as the one operator `>>`. The specification decides which
// is which from the space around a token, and in two cases from the brackets that are
// open at the token. Matching therefore has to classify the tokens as it goes. We work
// in two passes:
//
// - The first pass walks the tokens in order with a stack of the opening brackets that
//   are still open. It classifies each `<` and each token that begins with `>`, splits
//   the tokens that hold a closing angle bracket, and pairs each closing bracket with an
//   opening bracket from the stack.
// - The second pass computes the depth of each token from the pairs.
//
// The depths need a pass of their own because an error can undo a classification: an
// opening angle bracket that turns out to have no match becomes an operator again, and
// the tokens after it are then not inside it.
//

namespace SlangRemastered
{

namespace
{

/// Classifies and pairs the brackets of a list of tokens, which its client adds in order.
///
class BracketMatcher
{
public:
    BracketMatcher(TokenPool& pool, DiagnosticSink* sink)
        : m_pool(pool), m_sink(sink)
    {
    }

    /// Add the next token of the list.
    ///
    void addToken(Token token)
    {
        switch (token.getKind())
        {
        case LexemeKind::LessThan:
            if (isOpeningAngleBracket(token))
                token = withKind(token, LexemeKind::OpenAngleBracket);
            appendToken(token);
            return;

        case LexemeKind::GreaterThan:
        case LexemeKind::GreaterThanEquals:
        case LexemeKind::GreaterThanGreaterThan:
        case LexemeKind::GreaterThanGreaterThanEquals:
            addTokenThatBeginsWithGreaterThan(token);
            return;

        default:
            appendToken(token);
            return;
        }
    }

    /// Report the brackets that are still open, after every token has been added.
    ///
    void finish()
    {
        for (const TokenIndex openBracketIndex : m_openBracketIndices)
            reportUnclosedBracket(openBracketIndex);
        m_openBracketIndices.clear();
    }

    /// The tokens that have been added, as classified and split.
    ///
    List<Token> tokens;

    /// For each token of `tokens`, the index of the bracket that it is paired with, or
    /// `kNoToken`.
    ///
    List<TokenIndex> matchingBrackets;

private:
    /// Get a token that differs from `token` only in the kind of its raw lexeme.
    ///
    Token withKind(Token token, LexemeKind kind)
    {
        const TokenRecord* record = token.record;
        token.record = m_pool.createTokenRecord(
            m_pool.getLexemeRecord(kind, token.getSpelling()),
            record->getLeadingTrivia(),
            record->getTrailingTrivia());
        return token;
    }

    /// Is the innermost open bracket an opening angle bracket?
    ///
    bool isInnermostOpenBracketAngle() const
    {
        if (m_openBracketIndices.getCount() == 0)
            return false;
        return tokens[m_openBracketIndices.getLast()].getKind() == LexemeKind::OpenAngleBracket;
    }

    /// Is `token`, which is a `<`, an opening angle bracket?
    ///
    static bool isOpeningAngleBracket(const Token& token)
    {
        // An opening angle bracket hugs what it encloses, where a comparison operator has
        // space on both sides. A `<` that is not followed by space is therefore an opening
        // angle bracket.
        //
        if (!token.hasFlag(TokenFlag::BeforeSpace))
            return true;

        // A list in angle brackets can span lines, with a line break directly after the
        // `<`. A line break counts as space, so such a `<` needs a rule of its own: a `<`
        // that is the last token on its line is an opening angle bracket when it is not
        // preceded by space.
        //
        if (token.hasFlag(TokenFlag::AfterSpace))
            return false;
        return token.hasFlag(TokenFlag::LastOnLine);
    }

    /// Is `token`, which is a `>`, a closing angle bracket?
    ///
    bool isClosingAngleBracket(const Token& token) const
    {
        // A closing angle bracket hugs what it encloses, so a `>` that is not preceded by
        // space is a closing angle bracket.
        //
        if (!token.hasFlag(TokenFlag::AfterSpace))
            return true;

        // A list in angle brackets can span lines, with its `>` at the start of a line. A
        // `>` that is the first token on its line is a closing angle bracket when the
        // innermost open bracket is an angle bracket.
        //
        if (!token.hasFlag(TokenFlag::FirstOnLine))
            return false;
        return isInnermostOpenBracketAngle();
    }

    /// Add `token`, whose spelling begins with `>`.
    ///
    void addTokenThatBeginsWithGreaterThan(Token token)
    {
        // The scanner takes the longest lexeme, so it scans `>>`, `>=` and `>>=` where a
        // closing angle bracket stands directly before another `>` or before an `=`. Such
        // a token begins with a closing angle bracket when it is not preceded by space
        // and the innermost open bracket is an angle bracket. We then split the closing
        // angle bracket off, and look at the rest in the same way, because the rest of
        // `>>` or of `>>=` begins with `>` as well.
        //
        while (token.getKind() != LexemeKind::GreaterThan)
        {
            if (token.hasFlag(TokenFlag::AfterSpace))
                break;
            if (!isInnermostOpenBracketAngle())
                break;

            const Token rest = splitClosingAngleBracketOff(token);
            token = rest;

            // The rest of `>=` is the punctuation `=`, which needs no classification.
            //
            if (token.getKind() == LexemeKind::Equals)
            {
                appendToken(token);
                return;
            }
        }

        if (token.getKind() == LexemeKind::GreaterThan && isClosingAngleBracket(token))
            token = withKind(token, LexemeKind::CloseAngleBracket);
        appendToken(token);
    }

    /// Split `token`, whose spelling is longer than `>` and begins with it, into a closing
    /// angle bracket and the rest. Appends the closing angle bracket, and returns the
    /// rest.
    ///
    Token splitClosingAngleBracketOff(const Token& token)
    {
        const UnownedStringSlice spelling = token.getSpelling();
        const UnownedStringSlice restSpelling = spelling.tail(1);
        const ConstArrayView<const LexemeRecord*> noTrivia;

        // The closing angle bracket stands where the token began. A token is split only
        // when it is not preceded by space, so it has no leading trivia to keep, and the
        // closing angle bracket has no trivia after it either, because the rest follows it
        // directly. For the same reasons none of the four flags holds for it.
        //
        SLANG_RELEASE_ASSERT(!token.hasFlag(TokenFlag::AfterSpace));
        Token closingAngleBracket = token;
        closingAngleBracket.record = m_pool.createTokenRecord(
            m_pool.getLexemeRecord(LexemeKind::CloseAngleBracket, spelling.head(1)),
            noTrivia,
            noTrivia);
        closingAngleBracket.flags = 0;
        appendToken(closingAngleBracket);

        // The rest keeps the trailing trivia of the token and the flags that describe
        // what is after the token. Its kind is that of the operator or the punctuation
        // with its spelling.
        //
        LexemeKind restKind = LexemeKind::GreaterThan;
        if (restSpelling == UnownedStringSlice::fromLiteral(">="))
            restKind = LexemeKind::GreaterThanEquals;
        else if (restSpelling == UnownedStringSlice::fromLiteral("="))
            restKind = LexemeKind::Equals;
        else
            SLANG_RELEASE_ASSERT(restSpelling == UnownedStringSlice::fromLiteral(">"));

        Token rest = token;
        rest.record = m_pool.createTokenRecord(
            m_pool.getLexemeRecord(restKind, restSpelling),
            noTrivia,
            token.record->getTrailingTrivia());
        rest.loc = token.loc + 1;
        rest.flags = token.flags & (TokenFlag::BeforeSpace | TokenFlag::LastOnLine);
        return rest;
    }

    /// Append `token`, which is classified, to `tokens`, and pair it if it is a bracket.
    ///
    void appendToken(const Token& token)
    {
        const TokenIndex tokenIndex = tokens.getCount();
        tokens.add(token);
        matchingBrackets.add(kNoToken);

        const LexemeKind kind = token.getKind();
        if (LexemeClasses::kOpeningBracket.contains(kind))
            m_openBracketIndices.add(tokenIndex);
        else if (LexemeClasses::kClosingBracket.contains(kind))
            closeBracket(tokenIndex);
    }

    /// Get the kind of the opening bracket that a closing bracket of the kind
    /// `closingBracketKind` matches.
    ///
    static LexemeKind getMatchingOpeningBracketKind(LexemeKind closingBracketKind)
    {
        switch (closingBracketKind)
        {
        case LexemeKind::CloseParenthesis:
            return LexemeKind::OpenParenthesis;
        case LexemeKind::CloseSquareBracket:
            return LexemeKind::OpenSquareBracket;
        case LexemeKind::CloseCurlyBrace:
            return LexemeKind::OpenCurlyBrace;
        case LexemeKind::CloseAngleBracket:
            return LexemeKind::OpenAngleBracket;
        default:
            SLANG_UNEXPECTED("a lexeme kind that is not a closing bracket");
        }
    }

    /// Pair the closing bracket at `closingBracketIndex` of `tokens` with an open bracket.
    ///
    void closeBracket(TokenIndex closingBracketIndex)
    {
        // In a well-formed source unit, a closing bracket matches the innermost open
        // bracket. Where it does not, we look for the innermost open bracket that it does
        // match, on the assumption that the programmer forgot to close the brackets
        // inside that one, which is the more common mistake.
        //
        const LexemeKind openingBracketKind =
            getMatchingOpeningBracketKind(tokens[closingBracketIndex].getKind());
        Index stackIndex = m_openBracketIndices.getCount() - 1;
        while (stackIndex >= 0)
        {
            if (tokens[m_openBracketIndices[stackIndex]].getKind() == openingBracketKind)
                break;
            --stackIndex;
        }

        // A closing bracket that matches no open bracket is paired with nothing.
        //
        if (stackIndex < 0)
        {
            reportUnmatchedClosingBracket(closingBracketIndex);
            return;
        }

        // The open brackets inside the one that we found can no longer be closed.
        //
        for (Index unclosedIndex = stackIndex + 1; unclosedIndex < m_openBracketIndices.getCount();
             ++unclosedIndex)
        {
            reportUnclosedBracket(m_openBracketIndices[unclosedIndex]);
        }

        const TokenIndex openingBracketIndex = m_openBracketIndices[stackIndex];
        m_openBracketIndices.setCount(stackIndex);
        matchingBrackets[openingBracketIndex] = closingBracketIndex;
        matchingBrackets[closingBracketIndex] = openingBracketIndex;
    }

    /// Report the opening bracket at `tokenIndex` of `tokens`, which is never closed.
    ///
    void reportUnclosedBracket(TokenIndex tokenIndex)
    {
        Token& token = tokens[tokenIndex];
        if (token.getKind() != LexemeKind::OpenAngleBracket)
        {
            m_sink->diagnose(Diagnostics::UnclosedBracket{
                .bracket = token.getSpelling(),
                .location = token.getRange()});
            return;
        }

        // An angle bracket without a match is most often a comparison operator that the
        // programmer wrote without space around it, so the message says how the two are
        // told apart, and the token is an operator again for the phases that follow.
        //
        m_sink->diagnose(Diagnostics::UnmatchedAngleBracket{
            .bracket = token.getSpelling(),
            .location = token.getRange()});
        token = withKind(token, LexemeKind::LessThan);
    }

    /// Report the closing bracket at `tokenIndex` of `tokens`, which matches no open
    /// bracket.
    ///
    void reportUnmatchedClosingBracket(TokenIndex tokenIndex)
    {
        Token& token = tokens[tokenIndex];
        if (token.getKind() != LexemeKind::CloseAngleBracket)
        {
            m_sink->diagnose(Diagnostics::UnmatchedClosingBracket{
                .bracket = token.getSpelling(),
                .location = token.getRange()});
            return;
        }

        // As for an opening angle bracket without a match.
        //
        m_sink->diagnose(Diagnostics::UnmatchedAngleBracket{
            .bracket = token.getSpelling(),
            .location = token.getRange()});
        token = withKind(token, LexemeKind::GreaterThan);
    }

    TokenPool& m_pool;
    DiagnosticSink* m_sink;

    /// The indices in `tokens` of the opening brackets that are open, outermost first.
    ///
    List<TokenIndex> m_openBracketIndices;
};

} // namespace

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
        // A matched bracket is an opening bracket when its match comes after it.
        //
        const TokenIndex matchingIndex = matchingBrackets[tokenIndex];
        const bool isMatchedOpeningBracket = matchingIndex > tokenIndex;
        const bool isMatchedClosingBracket =
            matchingIndex != kNoToken && matchingIndex < tokenIndex;

        if (isMatchedClosingBracket)
            --depth;
        outBracketDepths[tokenIndex] = depth;
        if (isMatchedOpeningBracket)
            ++depth;
    }
}

void matchBrackets(TokenList& tokenList, TokenPool& pool, DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(sink);

    BracketMatcher matcher(pool, sink);
    for (const Token& token : tokenList.tokens)
        matcher.addToken(token);
    matcher.finish();

    tokenList.tokens = _Move(matcher.tokens);
    tokenList.matchingBrackets = _Move(matcher.matchingBrackets);
    computeBracketDepths(tokenList.tokens, tokenList.matchingBrackets, tokenList.bracketDepths);
}

} // namespace SlangRemastered
