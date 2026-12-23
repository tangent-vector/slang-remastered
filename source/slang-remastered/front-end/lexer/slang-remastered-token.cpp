// slang-remastered-token.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-token.h"

//
// This file implements `TokenPool`.
//
// The pool allocates each record, each spelling, and each list of trivia from one memory
// arena, which frees all of them at once when the pool is destroyed. The records have
// trivial destructors, so the pool does not have to run a destructor for any of them.
//

namespace SlangRemastered
{

// The arena runs no destructor, so a record must not need one.
//
static_assert(std::is_trivially_destructible_v<LexemeRecord>);
static_assert(std::is_trivially_destructible_v<TokenRecord>);

/// The size, in bytes, of the blocks in which the arena of a pool asks for memory.
///
static const size_t kArenaBlockSize = 64 * 1024;

TokenPool::TokenPool()
    : m_arena(kArenaBlockSize)
{
}

const LexemeRecord* TokenPool::getLexemeRecord(
    LexemeKind kind,
    UnownedStringSlice spelling,
    bool isMalformed)
{
    // The key that we look up refers to the caller's bytes, which need to be valid only
    // during this call.
    //
    const LexemeRecordKey lookupKey{kind, spelling, isMalformed};
    if (const LexemeRecord* const* foundRecord = m_lexemeRecords.tryGetValue(lookupKey))
        return *foundRecord;

    // The record, and the key that the dictionary keeps, refer to a copy of the spelling
    // that the arena owns, so both stay valid for as long as the pool.
    //
    const char* ownedCharacters = m_arena.allocateString(spelling.begin(), spelling.getLength());
    const UnownedStringSlice ownedSpelling(ownedCharacters, spelling.getLength());
    void* recordMemory = m_arena.allocateAligned(sizeof(LexemeRecord), alignof(LexemeRecord));
    const LexemeRecord* record = new (recordMemory) LexemeRecord(kind, ownedSpelling, isMalformed);
    m_lexemeRecords.add(LexemeRecordKey{kind, ownedSpelling, isMalformed}, record);
    return record;
}

const TokenRecord* TokenPool::createTokenRecord(
    const LexemeRecord* rawLexeme,
    ConstArrayView<const LexemeRecord*> leadingTrivia,
    ConstArrayView<const LexemeRecord*> trailingTrivia)
{
    SLANG_RELEASE_ASSERT(rawLexeme);

    // A token computes the location of its leading trivia from the number of bytes that
    // they cover, so we add up that number once, when we create the record.
    //
    Index leadingTriviaLength = 0;
    for (const LexemeRecord* trivia : leadingTrivia)
        leadingTriviaLength += trivia->getSpelling().getLength();

    const ConstArrayView<const LexemeRecord*> ownedLeadingTrivia = makeConstArrayView(
        m_arena.allocateAndCopyArray(leadingTrivia.getBuffer(), leadingTrivia.getCount()),
        leadingTrivia.getCount());
    const ConstArrayView<const LexemeRecord*> ownedTrailingTrivia = makeConstArrayView(
        m_arena.allocateAndCopyArray(trailingTrivia.getBuffer(), trailingTrivia.getCount()),
        trailingTrivia.getCount());
    void* recordMemory = m_arena.allocateAligned(sizeof(TokenRecord), alignof(TokenRecord));
    return new (recordMemory)
        TokenRecord(rawLexeme, ownedLeadingTrivia, ownedTrailingTrivia, leadingTriviaLength);
}

} // namespace SlangRemastered
