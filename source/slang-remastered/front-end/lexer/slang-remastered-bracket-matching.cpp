// slang-remastered-bracket-matching.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-bracket-matching.h"

#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Bracket Matching
//
// This file implements `matchBrackets`, which pairs up the brackets of a list of tokens:
// `(` with `)`, `[` with `]`, `{` with `}`, and an opening angle bracket with a closing
// one.
//
// The section "Brackets" of the chapter on lexical structure defines two relations that
// this file keeps apart. A closing bracket *corresponds* to every opening bracket of its
// own shape, and it *matches* the one opening bracket that it is paired with.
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
//   the tokens that begin with a closing angle bracket, and pairs each closing bracket
//   with an opening bracket from the stack.
// - The second pass computes the depth of each token from the pairs.
//
// The depths need a pass of their own because the depth of a token counts only the
// pairs that the token is inside, and whether an opening bracket has a match is not
// known until the walk reaches its closing bracket, or the end of the list.
//

namespace SlangRemastered
{

namespace
{

/// The shape of a bracket, which an opening bracket has in common with each closing
/// bracket that corresponds to it.
///
enum class BracketShape
{
    Parenthesis,
    SquareBracket,
    CurlyBrace,
    AngleBracket,
    Count,
};

/// Get the shape of a bracket of the kind `bracketKind`, which must be a kind of the
/// lexeme class `Bracket`.
///
BracketShape getBracketShape(LexemeKind bracketKind)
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

    /// Reject each bracket that is still open, as `rejectBracketWithoutMatch` does, after
    /// every token has been added.
    ///
    void finish()
    {
        for (const TokenIndex openBracketIndex : m_openBracketIndices)
            rejectBracketWithoutMatch(openBracketIndex);
        m_openBracketIndices.clear();
    }

    /// The tokens that have been added, as classified and split.
    ///
    List<Token> tokens;

    /// For each token of `tokens`, the index of the bracket that it matches, or
    /// `kNoToken`.
    ///
    List<TokenIndex> matchingBrackets;

private:
    /// Get a token that differs from `token` only in the kind of its raw lexeme.
    ///
    /// `token` must not be malformed.
    ///
    Token withKind(Token token, LexemeKind kind)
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

    /// Is `token`, which is a `>`, a closing angle bracket?
    ///
    bool isClosingAngleBracket(const Token& token) const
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

    /// Does `token` begin with a closing angle bracket that more characters follow in
    /// the same token?
    ///
    bool doesBeginWithClosingAngleBracketAndMore(const Token& token) const
    {
        // The scanner takes the longest lexeme, so it scans `>>`, `>=` and `>>=` where a
        // closing angle bracket stands directly before another `>` or before an `=`. No
        // token of another kind has more characters after a `>` that it begins with.
        //
        switch (token.getKind())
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
        if (!token.hasFlag(TokenFlag::PrecededBySpace))
            return true;
        return token.hasFlag(TokenFlag::FirstOnLine);
    }

    /// Add `token`, whose spelling begins with `>`.
    ///
    void addTokenThatBeginsWithGreaterThan(Token token)
    {
        // We split a closing angle bracket off the token for as long as the token begins
        // with one and holds more, because the rest of `>>` or of `>>=` begins with `>`
        // as well.
        //
        while (doesBeginWithClosingAngleBracketAndMore(token))
            token = splitClosingAngleBracketOff(token);

        // What is left is a `>`, a longer operator that begins with `>` and holds no
        // bracket, or the `=` that is the rest of a `>=`. Of those, only a `>` can be a
        // closing angle bracket.
        //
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

        // The closing angle bracket stands where the token began, so it keeps the leading
        // trivia of the token and the flags that describe what is before the token. It
        // has no trivia after it, and neither of the flags that describe what is after a
        // token, because the rest follows it directly.
        //
        Token closingAngleBracket = token;
        closingAngleBracket.record = m_pool.createTokenRecord(
            m_pool.getLexemeRecord(LexemeKind::CloseAngleBracket, spelling.head(1)),
            token.record->getLeadingTrivia(),
            noTrivia);
        closingAngleBracket.flags =
            token.flags & (TokenFlag::PrecededBySpace | TokenFlag::FirstOnLine);
        appendToken(closingAngleBracket);

        // The rest follows the closing angle bracket directly, so it has no leading
        // trivia. It keeps the trailing trivia of the token and the flags that describe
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
        rest.flags = token.flags & (TokenFlag::FollowedBySpace | TokenFlag::LastOnLine);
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
        {
            m_openBracketIndices.add(tokenIndex);
            ++getOpenBracketCount(getBracketShape(kind));
        }
        else if (LexemeClasses::kClosingBracket.contains(kind))
        {
            closeBracket(tokenIndex);
        }
    }

    /// Get the number of open brackets of the shape `shape`, as a variable that a caller
    /// can change.
    ///
    Index& getOpenBracketCount(BracketShape shape) { return m_openBracketCounts[Index(shape)]; }

    /// Remove the innermost open bracket from the stack of open brackets, and return its
    /// index in `tokens`.
    ///
    TokenIndex popInnermostOpenBracket()
    {
        const TokenIndex openBracketIndex = m_openBracketIndices.getLast();
        m_openBracketIndices.removeLast();
        --getOpenBracketCount(getBracketShape(tokens[openBracketIndex].getKind()));
        return openBracketIndex;
    }

    /// Pair the closing bracket at `closingBracketIndex` of `tokens` with an open bracket.
    ///
    void closeBracket(TokenIndex closingBracketIndex)
    {
        // The section "Matching" of the chapter says which opening bracket a closing
        // bracket matches: the innermost open bracket that it corresponds to. A closing
        // bracket that corresponds to no open bracket matches nothing. The count of the
        // open brackets of its shape tells us so without a walk down the stack, which
        // could otherwise take as long as the stack is deep for each such bracket.
        //
        const BracketShape shape = getBracketShape(tokens[closingBracketIndex].getKind());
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
        // the list, and not to the depth of the stack at each closing bracket.
        //
        for (;;)
        {
            const TokenIndex openBracketIndex = popInnermostOpenBracket();
            if (getBracketShape(tokens[openBracketIndex].getKind()) != shape)
            {
                rejectBracketWithoutMatch(openBracketIndex);
                continue;
            }

            matchingBrackets[openBracketIndex] = closingBracketIndex;
            matchingBrackets[closingBracketIndex] = openBracketIndex;
            return;
        }
    }

    /// Report the bracket at `tokenIndex` of `tokens`, which has no match, and make it an
    /// operator again if it is an angle bracket.
    ///
    /// The function reports nothing to a sink that takes no more lexical diagnostics.
    ///
    void rejectBracketWithoutMatch(TokenIndex tokenIndex)
    {
        // An angle bracket without a match is most often a comparison operator that the
        // programmer wrote without space around it. The specification makes such a token
        // an operator again for the phases that follow, and its error has a message of
        // its own, which says how the two are told apart.
        //
        Token& token = tokens[tokenIndex];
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

    TokenPool& m_pool;
    DiagnosticSink* m_sink;

    /// The indices in `tokens` of the opening brackets that are open, outermost first.
    ///
    List<TokenIndex> m_openBracketIndices;

    /// For each bracket shape, the number of entries of `m_openBracketIndices` that are
    /// brackets of that shape.
    ///
    Index m_openBracketCounts[Index(BracketShape::Count)] = {};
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
