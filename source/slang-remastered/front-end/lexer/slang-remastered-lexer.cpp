// slang-remastered-lexer.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"

#include "slang-remastered/front-end/lexer/slang-remastered-bracket-matching.h"
#include "slang-remastered/front-end/lexer/slang-remastered-language-directive.h"
#include "slang-remastered/front-end/lexer/slang-remastered-operator-fixity.h"
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "slang-remastered/front-end/lexer/slang-remastered-utf8.h"

//
// # The Lexer
//
// This file implements `lexSourceUnit`, which turns a source unit into the list of its
// tokens. The function carries out the phases of lexical processing, and this file
// implements the first three of them:
//
// - Setting the line starts of the source file
// - Finding and reporting the bytes of the source unit that are not well-formed UTF-8
// - Dividing the source unit into lexemes, and making tokens of them
//
// The two phases that follow each have a file of their own. Bracket matching, in
// `slang-remastered-bracket-matching.cpp`, runs along with the third phase: it takes
// each token as soon as the token is complete, because the brackets that are open at a
// `>` decide where the lexeme that begins with that `>` ends. The assignment of operator
// fixity, in `slang-remastered-operator-fixity.cpp`, works on the finished list of tokens.
//

namespace SlangRemastered
{

//
// ## Line Starts
//

/// Set the line starts of `sourceFile` by the line breaks that the specification defines.
///
static void setLineStarts(SourceFile* sourceFile)
{
    // A source file finds the line of a source location in a list of the offsets at which
    // its lines start. Left alone, it computes that list with a function that takes a
    // line feed with a carriage return after it as one line break, where the
    // specification makes them two. We compute the list ourselves, so that the line that
    // a diagnostic names is the line that the specification counts.
    //
    // The scanner exports the rule for a line break, so that the lines that we count
    // here are the lines that the line-break lexemes end.
    //
    const UnownedStringSlice text = sourceFile->getContent();
    const Index textLength = text.getLength();
    List<uint32_t> lineStartOffsets;
    lineStartOffsets.add(0);
    Index offset = 0;
    while (offset < textLength)
    {
        const Index lineBreakLength = getLineBreakLength(text.tail(offset));
        if (lineBreakLength == 0)
        {
            ++offset;
            continue;
        }
        offset += lineBreakLength;
        lineStartOffsets.add(uint32_t(offset));
    }
    sourceFile->setLineBreakOffsets(lineStartOffsets.getBuffer(), lineStartOffsets.getCount());
}

//
// ## Ill-Formed UTF-8
//

/// Get the text by which a message shows `bytes`: each byte as `0x` and two hexadecimal
/// digits, with a space between two bytes.
///
static String getByteSequenceText(UnownedStringSlice bytes)
{
    static const char kHexadecimalDigits[] = "0123456789ABCDEF";
    StringBuilder builder;
    for (const char byte : bytes)
    {
        if (builder.getLength() > 0)
            builder.appendChar(' ');
        builder.append("0x");
        builder.appendChar(kHexadecimalDigits[uint8_t(byte) >> 4]);
        builder.appendChar(kHexadecimalDigits[uint8_t(byte) & 0xF]);
    }
    return builder.produceString();
}

/// Find each sequence of bytes of `text` that is the UTF-8 encoding of no character, and
/// report it.
///
/// Appends the offset in `text` at which each such sequence begins to
/// `outIllFormedOffsets`, in ascending order. `textLoc` is the source location of the
/// first byte of `text`.
///
static void findAndReportIllFormedUTF8(
    UnownedStringSlice text,
    SourceLoc textLoc,
    DiagnosticSink* sink,
    List<Index>& outIllFormedOffsets)
{
    // The specification makes bytes that encode no character an error wherever they
    // stand, inside a comment as much as between two tokens. The scanner reports no such
    // bytes, because it takes them as part of a comment or of a text literal that they
    // are inside. We therefore find them in a pass of their own over the whole text. The
    // offsets that we collect tell `scanTokens` which lexemes hold such bytes, and are
    // malformed for that reason.
    //
    const Index textLength = text.getLength();
    Index offset = 0;
    while (offset < textLength)
    {
        // An ASCII character is always well formed, and most source text is ASCII, so we
        // decode only where a longer encoding begins.
        //
        if (uint8_t(text[offset]) < 0x80)
        {
            ++offset;
            continue;
        }

        const UnownedStringSlice rest = text.tail(offset);
        const DecodedCharacter character = decodeCharacter(rest);
        if (!character.isWellFormed)
        {
            // A lexeme that holds the bytes is malformed whether or not the sink still
            // takes lexical diagnostics, so we note the offset in either case.
            //
            outIllFormedOffsets.add(offset);
            if (shouldReportLexicalDiagnosticTo(sink))
            {
                sink->diagnose(
                    textLoc + offset,
                    LexerDiagnosticInfos::invalidUtf8ByteSequence,
                    getByteSequenceText(rest.head(character.byteCount)));
            }
        }
        offset += character.byteCount;
    }
}

//
// ## Tokens With Trivia
//
// The scanner gives us the lexemes of a source unit one at a time. A token of the list
// holds a lexeme that is not trivia, together with the trivia around it, by the
// productions of the specification:
//
//     TokenWithTrivia => LeadingTrivia Token TrailingTrivia
//
//     LeadingTrivia => Trivia*
//
//     TrailingTrivia => (Trivia - LineBreak)* LineBreak?
//
// The trailing trivia of a token are thus the trivia after the token on its line, with
// the line break that ends the line, and every other trivia lexeme is leading trivia of
// the token that follows it. We cannot make a token when we scan its lexeme, because its
// trailing trivia follow it, so `TokenListBuilder` keeps the token that it is collecting
// trailing trivia for as its *pending token*.
//
// A token that is complete goes to a `BracketMatcher`, which decides which `<` and `>`
// are angle brackets. The scanner takes the longest lexeme, so it scans `>>`, `>=` or
// `>>=` where a closing angle bracket stands directly before another `>` or before an
// `=`. Only the matcher knows whether the first `>` of such a lexeme closes an angle
// bracket. Where it does, the lexeme is that `>` alone, and the characters after it are
// scanned again, so that `A<B>==c` has the tokens `>` and `==`. `scanTokens` therefore
// asks the builder about each lexeme before it adds the lexeme.
//

namespace
{

/// Makes the tokens of a source unit from the lexemes of the source unit, which its
/// client adds in the order in which they stand.
///
class TokenListBuilder
{
public:
    /// Create a builder that adds the tokens that it makes to `bracketMatcher`, with
    /// records of `pool`.
    ///
    TokenListBuilder(TokenPool& pool, BracketMatcher& bracketMatcher)
        : m_pool(pool), m_bracketMatcher(bracketMatcher)
    {
    }

    /// Does a lexeme of the kind `kind`, which the client has scanned and is about to
    /// add, begin with a closing angle bracket that more characters of the lexeme
    /// follow?
    ///
    /// When it does, the client must add a lexeme that holds the `>` alone in its place.
    ///
    bool doesBeginWithClosingAngleBracketAndMore(LexemeKind kind)
    {
        // Only an operator can begin with a `>` and hold more.
        //
        if (!LexemeClasses::kOperator.contains(kind))
            return false;

        // The answer of the matcher depends on every token before the lexeme, and the
        // matcher does not have the pending token yet. An operator is a token, and a
        // token ends the trailing trivia of the token before it, so the pending token
        // is complete, and `addToken` would flush it before anything else.
        //
        flushPendingToken();
        return m_bracketMatcher.doesBeginWithClosingAngleBracketAndMore(
            kind,
            getFlagsBeforeNextToken());
    }

    /// Add the next lexeme of the source unit, which begins at `loc`.
    ///
    /// A line break ends its line, so the client notes only the ends of lines that have
    /// no line break, with `endCodeBlock` and `finish`.
    ///
    void addLexeme(LexemeKind kind, UnownedStringSlice spelling, bool isMalformed, SourceLoc loc)
    {
        const LexemeRecord* record = m_pool.getLexemeRecord(kind, spelling, isMalformed);
        if (LexemeClasses::kTrivia.contains(kind))
            addTrivia(record);
        else
            addToken(record, loc);
    }

    /// Note that a code block ends after the lexemes added so far.
    ///
    void endCodeBlock()
    {
        // The specification counts the last token of a code block as followed by space,
        // and the first token of a code block as preceded by space, whether or not trivia
        // stand there. The pending token is the last token that was added. When no
        // trivia were added after it, it is the last token of the code block that ends,
        // and the code block has no trivia after it.
        //
        if (m_hasPendingToken && !m_wasLastLexemeTrivia)
            m_pendingToken.flags |= TokenFlag::FollowedBySpace;
        m_wasLastLexemeTrivia = true;

        // The end of a code block ends a line, whether or not a line break stands there,
        // so that the document text after the code block is not trailing trivia of a
        // token of the code block.
        //
        endLine();
    }

    /// Add the end-of-source-unit token, which is at `loc`, after every lexeme of the
    /// source unit has been added and its last code block has been ended.
    ///
    void finish(SourceLoc loc)
    {
        // The end-of-source-unit token takes the trivia that are left as its leading
        // trivia. It stands after the end of the last code block, which ended a line, so
        // `addToken` makes it preceded by space and the first token on its line. The
        // specification also makes it followed by space and the last token on its line.
        //
        addToken(m_pool.getLexemeRecord(LexemeKind::EndOfSourceUnit, UnownedStringSlice()), loc);
        m_pendingToken.flags |= TokenFlag::FollowedBySpace | TokenFlag::LastOnLine;
        flushPendingToken();
    }

private:
    /// Note that a line ends after the lexemes added so far.
    ///
    /// A line ends at each line break, at the end of each code block, and at the end of
    /// the source unit.
    ///
    void endLine()
    {
        // The pending token is the last token that was added. When a token was added on
        // the line that ends, the pending token is therefore the last token on that line.
        //
        if (m_hasTokenOnLine)
            m_pendingToken.flags |= TokenFlag::LastOnLine;
        m_hasTokenOnLine = false;

        // The trailing trivia of a token do not go past the end of its line.
        //
        m_isCollectingTrailingTrivia = false;
    }

    /// Add a trivia lexeme: to the trailing trivia of the pending token, or to the leading
    /// trivia of the token that is to follow.
    ///
    void addTrivia(const LexemeRecord* record)
    {
        // A token is followed by space when the lexeme directly after it is trivia.
        //
        const bool isDirectlyAfterPendingToken = m_hasPendingToken && !m_wasLastLexemeTrivia;
        if (isDirectlyAfterPendingToken)
            m_pendingToken.flags |= TokenFlag::FollowedBySpace;
        m_wasLastLexemeTrivia = true;

        if (m_isCollectingTrailingTrivia)
            m_trailingTrivia.add(record);
        else
            m_leadingTrivia.add(record);

        // A line break ends its line. When a token stands on that line, the line break is
        // the last trailing trivia of that token, so we note the end of the line after we
        // have added the line break.
        //
        if (record->getKind() == LexemeKind::LineBreak)
            endLine();
    }

    /// Add a lexeme that is not trivia, which begins at `loc`, as the new pending token.
    ///
    void addToken(const LexemeRecord* record, SourceLoc loc)
    {
        // The token that was pending has all of its trailing trivia now.
        //
        flushPendingToken();

        m_pendingToken = Token{nullptr, loc, getFlagsBeforeNextToken()};
        m_pendingRawLexeme = record;
        m_pendingLeadingTrivia.swapWith(m_leadingTrivia);
        m_leadingTrivia.clear();
        m_hasPendingToken = true;
        m_isCollectingTrailingTrivia = true;
        m_hasTokenOnLine = true;
        m_wasLastLexemeTrivia = false;
    }

    /// Get the flags that describe what is before a token that is added next:
    /// `PrecededBySpace` and `FirstOnLine`, each of which the token has or lacks.
    ///
    TokenFlags getFlagsBeforeNextToken() const
    {
        // A token is preceded by space when the lexeme directly before it is trivia, or
        // when it is the first token of its code block, for which `m_wasLastLexemeTrivia`
        // is true as well.
        //
        TokenFlags flags = 0;
        if (m_wasLastLexemeTrivia)
            flags |= TokenFlag::PrecededBySpace;
        if (!m_hasTokenOnLine)
            flags |= TokenFlag::FirstOnLine;
        return flags;
    }

    /// Give the pending token to the bracket matcher, if there is one.
    ///
    void flushPendingToken()
    {
        if (!m_hasPendingToken)
            return;

        m_pendingToken.record = m_pool.createTokenRecord(
            m_pendingRawLexeme,
            m_pendingLeadingTrivia.getArrayView(),
            m_trailingTrivia.getArrayView());
        m_bracketMatcher.addToken(m_pendingToken);
        m_trailingTrivia.clear();
        m_hasPendingToken = false;
    }

    TokenPool& m_pool;
    BracketMatcher& m_bracketMatcher;

    /// Is there a pending token?
    ///
    bool m_hasPendingToken = false;

    /// The pending token, without its record, which `flushPendingToken` creates.
    ///
    Token m_pendingToken;

    /// The raw lexeme and the leading trivia of the pending token.
    ///
    const LexemeRecord* m_pendingRawLexeme = nullptr;
    List<const LexemeRecord*> m_pendingLeadingTrivia;

    /// The trailing trivia of the pending token that have been added so far.
    ///
    List<const LexemeRecord*> m_trailingTrivia;

    /// The trivia that have been added since the trailing trivia of the pending token
    /// ended, which are the leading trivia of the token that is to follow.
    ///
    List<const LexemeRecord*> m_leadingTrivia;

    /// Does a trivia lexeme that is added next belong to the trailing trivia of the
    /// pending token?
    ///
    bool m_isCollectingTrailingTrivia = false;

    /// Was the lexeme that was added last trivia? True also before any lexeme is added,
    /// and after the end of a code block.
    ///
    bool m_wasLastLexemeTrivia = true;

    /// Has a token been added since the current line started?
    ///
    bool m_hasTokenOnLine = false;
};

} // namespace

/// Check that the code blocks of `sourceUnit` are as `SourceUnit::codeBlocks` requires.
///
static void checkCodeBlocks(const SourceUnit& sourceUnit)
{
    const Index documentLength = sourceUnit.view->getContent().getLength();
    Index previousEndOffset = 0;
    for (const CodeBlock& codeBlock : sourceUnit.codeBlocks)
    {
        SLANG_RELEASE_ASSERT(Index(codeBlock.beginOffset) >= previousEndOffset);
        SLANG_RELEASE_ASSERT(codeBlock.endOffset >= codeBlock.beginOffset);
        SLANG_RELEASE_ASSERT(Index(codeBlock.endOffset) <= documentLength);
        previousEndOffset = codeBlock.endOffset;
    }
}

/// Get the offset in the document of `sourceUnit` at which the language directive of the
/// source unit begins, or -1 when the source unit has no language directive.
///
static Index findLanguageDirectiveOffset(const SourceUnit& sourceUnit)
{
    // The specification says where the language directive of a plain source file stands,
    // and does not yet say where the language directive of a document with several code
    // blocks stands. Until it does, we look for the directive in the first code block,
    // which is the whole of a plain source file.
    //
    if (sourceUnit.codeBlocks.getCount() == 0)
        return -1;
    const UnownedStringSlice documentText = sourceUnit.view->getContent();
    const CodeBlock& firstCodeBlock = sourceUnit.codeBlocks[0];
    const UnownedStringSlice firstCodeBlockText(
        documentText.begin() + firstCodeBlock.beginOffset,
        documentText.begin() + firstCodeBlock.endOffset);

    // `findLanguageDirectiveLine` takes the bytes of a file, and skips a byte-order mark
    // at their start. The text of a source view has no byte-order mark of its file,
    // because the source manager removes it. A U+FEFF that the text still begins with is
    // therefore a character of the source unit: it is an invalid token, and a source
    // unit in which a token precedes the `#language` has no language directive.
    //
    if (firstCodeBlockText.startsWith(UnownedStringSlice::fromLiteral("\xEF\xBB\xBF")))
        return -1;

    UnownedStringSlice languageDirectiveLine;
    if (!findLanguageDirectiveLine(firstCodeBlockText, languageDirectiveLine))
        return -1;
    return Index(languageDirectiveLine.begin() - documentText.begin());
}

/// Divide `sourceUnit` into lexemes, make tokens of the lexemes, and match the brackets
/// of the tokens.
///
/// The function sets the three lists of `outTokenList`, as `BracketMatcher::finish`
/// describes. `illFormedOffsets` holds the offsets in the document at which the
/// sequences of bytes that are not well-formed UTF-8 begin, in ascending order.
///
static void scanTokens(
    const SourceUnit& sourceUnit,
    const List<Index>& illFormedOffsets,
    TokenPool& pool,
    DiagnosticSink* sink,
    TokenList& outTokenList)
{
    const UnownedStringSlice documentText = sourceUnit.view->getContent();
    const SourceLoc documentLoc = sourceUnit.view->getRange().begin;
    const Index languageDirectiveOffset = findLanguageDirectiveOffset(sourceUnit);
    BracketMatcher bracketMatcher(pool, sink);
    TokenListBuilder builder(pool, bracketMatcher);

    // A lexeme that holds bytes that are not well-formed UTF-8 is malformed. We add the
    // lexemes in the order in which they stand, so one walk along `illFormedOffsets`
    // finds the offsets that each lexeme holds: every offset before the end of a lexeme
    // that an earlier lexeme did not hold is inside that lexeme.
    //
    Index illFormedOffsetIndex = 0;
    auto addLexeme = [&](LexemeKind kind, Index beginOffset, Index endOffset, bool isMalformed)
    {
        while (illFormedOffsetIndex < illFormedOffsets.getCount())
        {
            if (illFormedOffsets[illFormedOffsetIndex] >= endOffset)
                break;
            isMalformed = true;
            ++illFormedOffsetIndex;
        }
        builder.addLexeme(
            kind,
            documentText.subString(beginOffset, endOffset - beginOffset),
            isMalformed,
            documentLoc + beginOffset);
    };

    // The text between one code block and the next is document text, as is the text
    // before the first code block and the text after the last. We add each such text as
    // one trivia lexeme. A document need not have text at each of those places, and a
    // trivia lexeme is never empty.
    //
    auto addDocumentText = [&](Index beginOffset, Index endOffset)
    {
        if (beginOffset == endOffset)
            return;
        addLexeme(LexemeKind::DocumentText, beginOffset, endOffset, /* isMalformed: */ false);
    };

    Index documentTextBeginOffset = 0;
    for (const CodeBlock& codeBlock : sourceUnit.codeBlocks)
    {
        addDocumentText(documentTextBeginOffset, codeBlock.beginOffset);

        // We give the scanner the rest of the code block each time, and not the rest of
        // the document, so no lexeme extends past the end of its code block.
        //
        Index offset = codeBlock.beginOffset;
        while (offset < Index(codeBlock.endOffset))
        {
            const UnownedStringSlice restOfCodeBlock(
                documentText.begin() + offset,
                documentText.begin() + codeBlock.endOffset);
            const SourceLoc loc = documentLoc + offset;

            // The language directive is a lexeme only at the start of the
            // language-directive line, so the scanner has a function of its own for it.
            //
            ScannedLexeme lexeme;
            if (offset == languageDirectiveOffset)
                lexeme = scanLanguageDirective(restOfCodeBlock, loc, sink);
            else
                lexeme = scanLexeme(restOfCodeBlock, loc, sink);

            // Where the first `>` of a longer operator closes an angle bracket, the
            // lexeme is that `>` alone, and the next pass of the loop scans again from
            // the character after it.
            //
            if (builder.doesBeginWithClosingAngleBracketAndMore(lexeme.kind))
            {
                lexeme.kind = LexemeKind::GreaterThan;
                lexeme.spelling = lexeme.spelling.head(1);
            }

            const Index endOffset = offset + lexeme.spelling.getLength();
            addLexeme(lexeme.kind, offset, endOffset, lexeme.isMalformed);
            offset = endOffset;
        }

        builder.endCodeBlock();
        documentTextBeginOffset = codeBlock.endOffset;
    }
    addDocumentText(documentTextBeginOffset, documentText.getLength());
    builder.finish(documentLoc + documentText.getLength());
    bracketMatcher.finish(outTokenList);
}

//
// ## The Phases Together
//

TokenList lexSourceUnit(const SourceUnit& sourceUnit, TokenPool& pool, DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(sourceUnit.view);
    SLANG_RELEASE_ASSERT(sink);
    checkCodeBlocks(sourceUnit);

    // The line starts come first, so that every diagnostic of the later phases names the
    // line that the specification counts.
    //
    setLineStarts(sourceUnit.view->getSourceFile());

    // Scanning needs to know which bytes are not well-formed UTF-8, to mark the lexemes
    // that hold them as malformed.
    //
    List<Index> illFormedOffsets;
    findAndReportIllFormedUTF8(
        sourceUnit.view->getContent(),
        sourceUnit.view->getRange().begin,
        sink,
        illFormedOffsets);

    // The fixity of an operator depends on which `<` and `>` bracket matching makes
    // angle brackets, so the assignment of fixity comes after scanning, which matches
    // the brackets as it goes.
    //
    TokenList tokenList;
    scanTokens(sourceUnit, illFormedOffsets, pool, sink, tokenList);
    assignOperatorFixity(tokenList, sink);
    return tokenList;
}

} // namespace SlangRemastered
