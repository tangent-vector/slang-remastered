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

/// Matches the brackets of the tokens of a source unit, which a client adds in the order
/// in which they stand.
///
/// The sections "Angle Brackets" and "Matching" of the chapter on lexical structure of
/// the specification define the result, which `finish` gives. A matcher does three
/// things:
///
/// - It decides which `<` and `>` operators are angle brackets, and gives each of those
///   the kind `OpenAngleBracket` or `CloseAngleBracket`.
/// - It pairs each opening bracket with the closing bracket that matches it.
/// - It computes the bracket depth of each token.
///
/// A matcher reports an error to its sink for each closing bracket that matches no
/// opening bracket, and for each opening bracket that is never closed, unless
/// `shouldReportLexicalDiagnosticTo` is false for the sink. Such a bracket has no match,
/// and it does not count toward the depth of a token. An angle bracket without a match
/// is an operator again.
///
/// A client adds the tokens one at a time, and cannot scan the whole source unit first,
/// because the brackets that are open decide where one lexeme ends. The scanner takes
/// the longest lexeme, so it scans `>>`, `>=` or `>>=` where a closing angle bracket
/// stands directly before another `>` or before an `=`. Where the first `>` of such a
/// lexeme closes an angle bracket, the chapter makes that `>` a token of its own, and
/// has the characters after it lexed again. A client therefore calls
/// `doesBeginWithClosingAngleBracketAndMore` for each operator that it has scanned,
/// before it adds the operator. When the answer is yes, the client adds a `>` alone in
/// place of the operator, and scans again from the character after that `>`.
///
class BracketMatcher
{
public:
    /// Create a matcher that creates the records that it needs in `pool`, and reports
    /// to `sink`, which must not be null.
    ///
    BracketMatcher(TokenPool& pool, DiagnosticSink* sink);

    /// Does an operator of the kind `operatorKind`, which would be the next token, begin
    /// with a closing angle bracket that more characters of the operator follow?
    ///
    /// `flagsBeforeToken` holds the flags `PrecededBySpace` and `FirstOnLine` that the
    /// operator would have as the next token. The answer depends on the tokens that
    /// have been added.
    ///
    bool doesBeginWithClosingAngleBracketAndMore(
        LexemeKind operatorKind,
        TokenFlags flagsBeforeToken) const;

    /// Add the next token of the source unit.
    ///
    /// The flags of `token` must describe the space around the token, as `TokenFlag`
    /// defines them, and the record of `token` must be a record of the pool of the
    /// matcher. `token` must not be an operator for which
    /// `doesBeginWithClosingAngleBracketAndMore` is true.
    ///
    void addToken(Token token);

    /// Finish matching, after every token of the source unit has been added, and move
    /// the result into `outTokenList`.
    ///
    /// The function sets `tokens` to the tokens that were added, as the matcher
    /// classified them, and it sets `matchingBrackets` and `bracketDepths`. It reads
    /// nothing of `outTokenList`. No token can be added to a matcher after the call.
    ///
    void finish(TokenList& outTokenList);

private:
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
    static BracketShape getBracketShape(LexemeKind bracketKind);

    /// Get a token that differs from `token` only in the kind of its raw lexeme.
    ///
    /// `token` must not be malformed.
    ///
    Token withKind(Token token, LexemeKind kind);

    /// Is the innermost open bracket an opening angle bracket?
    ///
    bool isInnermostOpenBracketAngle() const;

    /// Is `token`, which is a `<`, an opening angle bracket?
    ///
    static bool isOpeningAngleBracket(const Token& token);

    /// Is `token`, which is a `>`, a closing angle bracket?
    ///
    bool isClosingAngleBracket(const Token& token) const;

    /// Append `token`, which is classified, to the tokens, and pair it if it is a
    /// bracket.
    ///
    void appendToken(const Token& token);

    /// Get the number of open brackets of the shape `shape`, as a variable that a caller
    /// can change.
    ///
    Index& getOpenBracketCount(BracketShape shape) { return m_openBracketCounts[Index(shape)]; }

    /// Remove the innermost open bracket from the stack of open brackets, and return its
    /// index in the tokens.
    ///
    TokenIndex popInnermostOpenBracket();

    /// Pair the closing bracket at `closingBracketIndex` of the tokens with an open
    /// bracket.
    ///
    void closeBracket(TokenIndex closingBracketIndex);

    /// Report the bracket at `tokenIndex` of the tokens, which has no match, and make it
    /// an operator again if it is an angle bracket.
    ///
    /// The function reports nothing to a sink that takes no more lexical diagnostics.
    ///
    void rejectBracketWithoutMatch(TokenIndex tokenIndex);

    TokenPool& m_pool;
    DiagnosticSink* m_sink;

    /// The tokens that have been added, as classified.
    ///
    List<Token> m_tokens;

    /// For each token of `m_tokens`, the index of the bracket that it matches, or
    /// `kNoToken`.
    ///
    List<TokenIndex> m_matchingBrackets;

    /// The indices in `m_tokens` of the opening brackets that are open, outermost first.
    ///
    List<TokenIndex> m_openBracketIndices;

    /// For each bracket shape, the number of entries of `m_openBracketIndices` that are
    /// brackets of that shape.
    ///
    Index m_openBracketCounts[Index(BracketShape::Count)] = {};
};

} // namespace SlangRemastered
