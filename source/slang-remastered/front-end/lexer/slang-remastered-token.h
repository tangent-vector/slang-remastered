// slang-remastered-token.h
#pragma once

///
/// This file declares the types with which the remastered front end represents the
/// lexemes and the tokens of a source unit. `lexer.md` defines the terms *lexeme*,
/// *token*, *trivia*, *spelling* and *lexeme kind*.
///
/// The representation separates what many lexemes share from what belongs to one place in
/// a source unit:
///
/// - A *record* holds what does not depend on where a lexeme or a token stands. A
///   `LexemeRecord` holds a kind, a spelling, and whether the lexeme is malformed, and
///   all the lexemes of a pool that agree in those three share one record. A
///   `TokenRecord` holds the record of a token's own lexeme together with the records of
///   the trivia around it, and each token has a record of its own. A `TokenPool` creates
///   the records and owns them, and a record never changes.
/// - An *occurrence* is a record at a source location: a `Lexeme` or a `Token`. An
///   occurrence is a small value that code copies freely, and it is valid for as long as
///   the pool that owns its record.
///
/// A `TokenList` holds the tokens of a source unit in order. Each token holds its
/// leading and its trailing trivia, so the list holds every lexeme of the source unit,
/// and the concatenation of the spellings of its lexemes is the text of the source unit.
///

#include "slang-remastered/front-end/lexer/slang-remastered-lexeme-kinds.h"
#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-source-loc-names.h"

#include <type_traits>

namespace SlangRemastered
{

class TokenPool;

/// What every lexeme of one kind, one spelling, and one malformedness shares.
///
/// A `TokenPool` holds exactly one record for each such combination that it has been
/// asked for, so two lexemes of one pool that are alike in all three have the same
/// record. In particular, two identifiers of one pool have the same name exactly when
/// they have the same record, so code can compare the records in place of the names.
///
class LexemeRecord
{
public:
    /// Get the kind of the lexemes of this record.
    ///
    LexemeKind getKind() const { return m_kind; }

    /// Get the spelling of the lexemes of this record.
    ///
    /// The pool owns the bytes of the spelling, so the spelling is valid for as long as
    /// the pool, whether or not the text that a lexeme was scanned from still is.
    ///
    UnownedStringSlice getSpelling() const { return m_spelling; }

    /// Are the lexemes of this record malformed, as `lexer.md` defines the term?
    ///
    /// The spelling of a malformed literal need not have the form of a literal, so code
    /// that computes the value of a literal must not rely on that form.
    ///
    bool isMalformed() const { return m_isMalformed; }

private:
    friend class TokenPool;

    LexemeRecord(LexemeKind kind, UnownedStringSlice spelling, bool isMalformed)
        : m_kind(kind), m_spelling(spelling), m_isMalformed(isMalformed)
    {
    }

    LexemeKind m_kind;
    UnownedStringSlice m_spelling;
    bool m_isMalformed;
};

/// One lexeme of a source unit: a lexeme record at a source location.
///
struct Lexeme
{
    /// The record of the lexeme, which is never null for a lexeme of a source unit.
    ///
    const LexemeRecord* record = nullptr;

    /// The source location of the first byte of the lexeme.
    ///
    SourceLoc loc;

    /// Get the kind of the lexeme.
    ///
    LexemeKind getKind() const { return record->getKind(); }

    /// Get the spelling of the lexeme.
    ///
    UnownedStringSlice getSpelling() const { return record->getSpelling(); }

    /// Get the source range of the lexeme, from its first byte up to, but not including,
    /// the byte after its last.
    ///
    SourceRange getRange() const { return SourceRange(loc, loc + getSpelling().getLength()); }
};

/// The lexemes of one token: its raw lexeme, and the trivia around it.
///
/// The *raw lexeme* of a token is the token's own lexeme, without the trivia around it.
/// A pool creates a record for each token, and does not look for an earlier record with
/// the same lexemes, so two tokens that look alike have two records.
///
class TokenRecord
{
public:
    /// Get the record of the raw lexeme of the token of this record.
    ///
    const LexemeRecord* getRawLexeme() const { return m_rawLexeme; }

    /// Get the records of the leading trivia of the token of this record, in the order
    /// in which the trivia stand in the source unit.
    ///
    ConstArrayView<const LexemeRecord*> getLeadingTrivia() const { return m_leadingTrivia; }

    /// Get the records of the trailing trivia of the token of this record, in the order
    /// in which the trivia stand in the source unit.
    ///
    ConstArrayView<const LexemeRecord*> getTrailingTrivia() const { return m_trailingTrivia; }

    /// Get the number of bytes of the spellings of the leading trivia together.
    ///
    Index getLeadingTriviaLength() const { return m_leadingTriviaLength; }

private:
    friend class TokenPool;

    TokenRecord(
        const LexemeRecord* rawLexeme,
        ConstArrayView<const LexemeRecord*> leadingTrivia,
        ConstArrayView<const LexemeRecord*> trailingTrivia,
        Index leadingTriviaLength)
        : m_rawLexeme(rawLexeme)
        , m_leadingTrivia(leadingTrivia)
        , m_trailingTrivia(trailingTrivia)
        , m_leadingTriviaLength(leadingTriviaLength)
    {
    }

    const LexemeRecord* m_rawLexeme;
    ConstArrayView<const LexemeRecord*> m_leadingTrivia;
    ConstArrayView<const LexemeRecord*> m_trailingTrivia;
    Index m_leadingTriviaLength;
};

/// The trivia on one side of a token, in the order in which they stand in the source
/// unit.
///
/// Iterating over the list gives each trivia lexeme with its source location.
///
class TriviaList
{
public:
    /// The position of an iteration over a trivia list.
    ///
    /// Two positions of one list are equal when they refer to the same record. The
    /// position that `end` returns has no source location, so `loc` takes no part in the
    /// comparison.
    ///
    struct Iterator
    {
        Lexeme operator*() const { return Lexeme{*record, loc}; }

        Iterator& operator++()
        {
            loc = loc + (*record)->getSpelling().getLength();
            ++record;
            return *this;
        }

        bool operator!=(const Iterator& other) const { return record != other.record; }

        /// The place in the list of the record of the lexeme at this position.
        ///
        const LexemeRecord* const* record;

        /// The source location of the first byte of the lexeme at this position.
        ///
        SourceLoc loc;
    };

    /// Create the list of the trivia lexemes with the records `records`, of which the
    /// first begins at `loc`.
    ///
    TriviaList(ConstArrayView<const LexemeRecord*> records, SourceLoc loc)
        : m_records(records), m_loc(loc)
    {
    }

    /// Get the position of the first lexeme of the list, for a range-based `for` loop.
    ///
    Iterator begin() const { return Iterator{m_records.begin(), m_loc}; }

    /// Get the position after the last lexeme of the list, which has no source location.
    ///
    Iterator end() const { return Iterator{m_records.end(), SourceLoc()}; }

    /// Get the number of lexemes of the list.
    ///
    Index getCount() const { return m_records.getCount(); }

private:
    ConstArrayView<const LexemeRecord*> m_records;
    SourceLoc m_loc;
};

/// The facts about the space around a token that the rules of the language read.
///
/// The section "Spacing" of the chapter on lexical structure defines the four terms, and
/// gives the end-of-source-unit token all four flags.
///
using TokenFlags = uint8_t;
struct TokenFlag
{
    enum Enum : TokenFlags
    {
        /// The token is preceded by space: the lexeme before it is trivia, or the token is
        /// the first of its code block.
        ///
        PrecededBySpace = 1 << 0,

        /// The token is followed by space: the lexeme after it is trivia, or the token is
        /// the last of its code block.
        ///
        FollowedBySpace = 1 << 1,

        /// No token stands between the start of the token's line and the token.
        ///
        FirstOnLine = 1 << 2,

        /// No token stands between the token and the end of its line.
        ///
        LastOnLine = 1 << 3,
    };
};

/// The fixity of an operator token: whether the token stands before its operand, after
/// its operand, or between two operands.
///
/// The section "Operator Fixity" of the chapter on lexical structure says which fixity
/// the space around an operator token gives it.
///
enum class OperatorFixity : uint8_t
{
    /// The token is not an operator, or `assignOperatorFixity` has not run.
    ///
    None,
    Prefix,
    Infix,
    Postfix,
};

/// One token of a source unit: a token record at a source location, with the flags that
/// describe the space around the token and the fixity of the token.
///
/// A `Token` is what the chapter on lexical structure calls a *token with trivia*: it
/// holds the trivia around its raw lexeme. The members that give a kind, a spelling, a
/// source location or a source range describe the raw lexeme alone.
///
struct Token
{
    /// The record of the token, which is never null for a token of a source unit.
    ///
    const TokenRecord* record = nullptr;

    /// The source location of the first byte of the raw lexeme of the token.
    ///
    SourceLoc loc;

    /// The facts about the space around the token.
    ///
    TokenFlags flags = 0;

    /// The fixity of the token.
    ///
    OperatorFixity fixity = OperatorFixity::None;

    /// Get the kind of the raw lexeme of the token.
    ///
    LexemeKind getKind() const { return record->getRawLexeme()->getKind(); }

    /// Get the spelling of the raw lexeme of the token.
    ///
    UnownedStringSlice getSpelling() const { return record->getRawLexeme()->getSpelling(); }

    /// Is the raw lexeme of the token malformed?
    ///
    bool isMalformed() const { return record->getRawLexeme()->isMalformed(); }

    /// Does the token have the flag `flag`?
    ///
    bool hasFlag(TokenFlag::Enum flag) const { return (flags & flag) != 0; }

    /// Get the raw lexeme of the token.
    ///
    Lexeme getRawLexeme() const { return Lexeme{record->getRawLexeme(), loc}; }

    /// Get the source range of the raw lexeme of the token.
    ///
    SourceRange getRange() const { return getRawLexeme().getRange(); }

    /// Get the leading trivia of the token: the trivia between the trailing trivia of the
    /// token before it, or the start of the source unit, and the token.
    ///
    TriviaList getLeadingTrivia() const
    {
        return TriviaList(record->getLeadingTrivia(), loc + (-record->getLeadingTriviaLength()));
    }

    /// Get the trailing trivia of the token: the trivia after the token on its line, up
    /// to and including the line break that ends the line.
    ///
    TriviaList getTrailingTrivia() const
    {
        return TriviaList(record->getTrailingTrivia(), loc + getSpelling().getLength());
    }
};

//
// A list of tokens holds a `Token` for each token of a source unit, and code copies
// occurrences freely, so the two types have to stay cheap to copy. The bound on the size
// of a `Token` is the size of a pointer, a source location, and the flags and the fixity
// with their padding. A change that needs more room in a `Token` can raise the bound,
// and should first consider whether the new fact belongs in the `TokenRecord`.
//

static_assert(std::is_trivially_copyable_v<Lexeme>);
static_assert(std::is_trivially_copyable_v<Token>);
static_assert(sizeof(Token) <= 16);

/// The owner of lexeme records and token records.
///
/// A pool belongs to one compilation, and one thread uses it at a time. Every record
/// that the pool creates, and the spelling of every lexeme record, is valid until the
/// pool is destroyed.
///
class TokenPool
{
public:
    TokenPool();
    TokenPool(const TokenPool&) = delete;
    TokenPool& operator=(const TokenPool&) = delete;

    /// Get the record for the lexemes of the given kind, spelling, and malformedness.
    ///
    /// The pool creates the record, with a copy of `spelling`, the first time that it is
    /// asked for the combination, and returns that record each time after.
    ///
    const LexemeRecord* getLexemeRecord(
        LexemeKind kind,
        UnownedStringSlice spelling,
        bool isMalformed = false);

    /// Create a record for a token with the given raw lexeme and trivia.
    ///
    /// Each call creates a record. Every lexeme record must be one that this pool
    /// created. The pool copies the two lists, so a caller can change them after the
    /// call.
    ///
    const TokenRecord* createTokenRecord(
        const LexemeRecord* rawLexeme,
        ConstArrayView<const LexemeRecord*> leadingTrivia,
        ConstArrayView<const LexemeRecord*> trailingTrivia);

private:
    /// What identifies a lexeme record.
    ///
    struct LexemeRecordKey
    {
        LexemeKind kind;
        UnownedStringSlice spelling;
        bool isMalformed;

        bool operator==(const LexemeRecordKey& other) const
        {
            return kind == other.kind && isMalformed == other.isMalformed &&
                   spelling == other.spelling;
        }

        HashCode64 getHashCode() const
        {
            return combineHash(spelling.getHashCode(), HashCode64(kind), HashCode64(isMalformed));
        }
    };

    /// The memory of the records, of the spellings, and of the lists of trivia.
    ///
    MemoryArena m_arena;

    /// The lexeme records that the pool has created. The spelling of a key is the
    /// spelling of its record, which the pool owns.
    ///
    Dictionary<LexemeRecordKey, const LexemeRecord*> m_lexemeRecords;
};

/// An index of a token in a `TokenList`.
///
using TokenIndex = Index;

/// The value of a `TokenIndex` that refers to no token.
///
inline constexpr TokenIndex kNoToken = -1;

/// The tokens of a source unit, in the order in which they stand in it.
///
/// `tokens` has one entry for each token. Once bracket matching has run, the other two
/// lists have one entry for each token as well, and before that they are empty. The
/// last token of a list that `lexSourceUnit` returns has the kind
/// `LexemeKind::EndOfSourceUnit`, and no other token has that kind.
///
struct TokenList
{
    /// The tokens.
    ///
    List<Token> tokens;

    /// For each token, the index of the bracket that it matches, when the token is a
    /// bracket that bracket matching paired with another, and `kNoToken` otherwise.
    ///
    List<TokenIndex> matchingBrackets;

    /// For each token, its depth: the number of matched pairs of brackets that the token
    /// is inside. A bracket is not inside its own pair.
    ///
    List<uint32_t> bracketDepths;
};

} // namespace SlangRemastered
