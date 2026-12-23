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
// tokens. The function carries out the phases of lexical processing in order, and this
// file implements the first three of them:
//
// - Setting the line starts of the source file
// - Reporting the bytes of the source unit that are not well-formed UTF-8
// - Dividing the source unit into lexemes, and making tokens of them
//
// The two phases that follow work on the list of tokens alone, and each has a file of its
// own: `slang-remastered-bracket-matching.cpp` and `slang-remastered-operator-fixity.cpp`.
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
    const UnownedStringSlice text = sourceFile->getContent();
    const Index textLength = text.getLength();
    List<uint32_t> lineStartOffsets;
    lineStartOffsets.add(0);
    for (Index offset = 0; offset < textLength; ++offset)
    {
        const char byte = text[offset];
        if (byte != '\n' && byte != '\r')
            continue;

        // A carriage return with a line feed directly after it is one line break, so the
        // next line starts after the line feed.
        //
        const bool isLineFeedNext = offset + 1 < textLength && text[offset + 1] == '\n';
        if (byte == '\r' && isLineFeedNext)
            ++offset;
        lineStartOffsets.add(uint32_t(offset + 1));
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

/// Report each sequence of bytes of `text` that is the UTF-8 encoding of no character.
///
/// `textLoc` is the source location of the first byte of `text`.
///
static void reportIllFormedUTF8(UnownedStringSlice text, SourceLoc textLoc, DiagnosticSink* sink)
{
    // The specification defines a source unit as a sequence of characters, so bytes that
    // encode no character are an error wherever they stand, inside a comment as much as
    // between two tokens. The lexical grammar does not apply to such bytes, so we find
    // them in a pass of their own, before any lexeme is scanned, and the scanner then
    // treats them as it treats a character that begins no lexeme.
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

        const UnownedStringSlice rest(text.begin() + offset, text.end());
        const DecodedCharacter character = decodeCharacter(rest);
        if (!character.isWellFormed)
        {
            // A sink that takes no more lexical diagnostics takes none for the rest of
            // the text either, so we stop looking.
            //
            if (!shouldReportLexicalDiagnosticTo(sink))
                return;
            sink->diagnose(
                textLoc + offset,
                LexerDiagnosticInfos::invalidUtf8ByteSequence,
                getByteSequenceText(rest.head(character.byteCount)));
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

namespace
{

/// Makes the tokens of a source unit from the lexemes of the source unit, which its
/// client adds in the order in which they stand.
///
class TokenListBuilder
{
public:
    /// Create a builder that appends the tokens that it makes to `tokens`, with records of
    /// `pool`.
    ///
    TokenListBuilder(TokenPool& pool, List<Token>& tokens)
        : m_pool(pool), m_tokens(tokens)
    {
    }

    /// Add the next lexeme of the source unit, which begins at `loc`.
    ///
    void addLexeme(LexemeKind kind, UnownedStringSlice spelling, bool isMalformed, SourceLoc loc)
    {
        const LexemeRecord* record = m_pool.getLexemeRecord(kind, spelling, isMalformed);
        if (LexemeClasses::kTrivia.contains(kind))
            addTrivia(record);
        else
            addToken(record, loc);
    }

    /// Note that a line ends after the lexemes added so far.
    ///
    /// A line ends at each line break, which `addLexeme` notes itself, and at the end of
    /// each code block, which the client notes with this function.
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

    /// Add the end-of-source-unit token, which is at `loc`, after every lexeme of the
    /// source unit has been added.
    ///
    void finish(SourceLoc loc)
    {
        // The last token before the end-of-source-unit token is followed by space, by the
        // definition of that term, and it is the last token on its line.
        //
        if (m_hasPendingToken)
            m_pendingToken.flags |= TokenFlag::BeforeSpace;
        endLine();

        // The end-of-source-unit token takes the trivia that are left as its leading
        // trivia. Nothing follows it, so we give it the two flags of a token that nothing
        // follows on its line.
        //
        addToken(m_pool.getLexemeRecord(LexemeKind::EndOfSourceUnit, UnownedStringSlice()), loc);
        m_pendingToken.flags |= TokenFlag::BeforeSpace | TokenFlag::LastOnLine;
        flushPendingToken();
    }

private:
    /// Add a trivia lexeme: to the trailing trivia of the pending token, or to the leading
    /// trivia of the token that is to follow.
    ///
    void addTrivia(const LexemeRecord* record)
    {
        // A token is followed by space when the lexeme directly after it is trivia.
        //
        const bool isDirectlyAfterPendingToken = m_hasPendingToken && !m_wasLastLexemeTrivia;
        if (isDirectlyAfterPendingToken)
            m_pendingToken.flags |= TokenFlag::BeforeSpace;
        m_wasLastLexemeTrivia = true;

        if (m_isCollectingTrailingTrivia)
            m_trailingTrivia.add(record);
        else
            m_leadingTrivia.add(record);

        // A line break is the last trailing trivia of the pending token, so we note the
        // end of the line after we have added it.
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

        // A token is preceded by space when the lexeme directly before it is trivia, or
        // when it is the first token, for which `m_wasLastLexemeTrivia` starts out true.
        //
        TokenFlags flags = 0;
        if (m_wasLastLexemeTrivia)
            flags |= TokenFlag::AfterSpace;
        if (!m_hasTokenOnLine)
            flags |= TokenFlag::FirstOnLine;

        m_pendingToken = Token{nullptr, loc, flags};
        m_pendingRawLexeme = record;
        m_pendingLeadingTrivia.swapWith(m_leadingTrivia);
        m_leadingTrivia.clear();
        m_hasPendingToken = true;
        m_isCollectingTrailingTrivia = true;
        m_hasTokenOnLine = true;
        m_wasLastLexemeTrivia = false;
    }

    /// Append the pending token to the list, if there is one.
    ///
    void flushPendingToken()
    {
        if (!m_hasPendingToken)
            return;

        m_pendingToken.record = m_pool.createTokenRecord(
            m_pendingRawLexeme,
            m_pendingLeadingTrivia.getArrayView(),
            m_trailingTrivia.getArrayView());
        m_tokens.add(m_pendingToken);
        m_trailingTrivia.clear();
        m_hasPendingToken = false;
    }

    TokenPool& m_pool;
    List<Token>& m_tokens;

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

    /// Was the lexeme that was added last trivia? True before any lexeme is added.
    ///
    bool m_wasLastLexemeTrivia = true;

    /// Has a token been added since the current line started?
    ///
    bool m_hasTokenOnLine = false;
};

} // namespace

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

    UnownedStringSlice languageDirectiveLine;
    if (!findLanguageDirectiveLine(firstCodeBlockText, languageDirectiveLine))
        return -1;
    return Index(languageDirectiveLine.begin() - documentText.begin());
}

/// Divide `sourceUnit` into lexemes, and append the tokens that the lexemes make to
/// `tokens`.
///
static void scanTokens(
    const SourceUnit& sourceUnit,
    TokenPool& pool,
    DiagnosticSink* sink,
    List<Token>& tokens)
{
    const UnownedStringSlice documentText = sourceUnit.view->getContent();
    const SourceLoc documentLoc = sourceUnit.view->getRange().begin;
    const Index languageDirectiveOffset = findLanguageDirectiveOffset(sourceUnit);
    TokenListBuilder builder(pool, tokens);

    // The text of the document before a code block, since the code block before it, is
    // document text, which we add as one trivia lexeme. A document need not have text
    // there, and a lexeme is never empty.
    //
    auto addDocumentText = [&](Index beginOffset, Index endOffset)
    {
        if (beginOffset == endOffset)
            return;
        builder.addLexeme(
            LexemeKind::DocumentText,
            documentText.subString(beginOffset, endOffset - beginOffset),
            false,
            documentLoc + beginOffset);
    };

    Index documentTextBeginOffset = 0;
    for (const CodeBlock& codeBlock : sourceUnit.codeBlocks)
    {
        SLANG_RELEASE_ASSERT(Index(codeBlock.beginOffset) >= documentTextBeginOffset);
        SLANG_RELEASE_ASSERT(codeBlock.endOffset >= codeBlock.beginOffset);
        SLANG_RELEASE_ASSERT(Index(codeBlock.endOffset) <= documentText.getLength());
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

            builder.addLexeme(lexeme.kind, lexeme.spelling, lexeme.isMalformed, loc);
            offset += lexeme.spelling.getLength();
        }

        // The end of a code block ends a line, whether or not a line break stands there,
        // so that the document text after the code block is not trailing trivia of a
        // token of the code block.
        //
        builder.endLine();
        documentTextBeginOffset = codeBlock.endOffset;
    }
    addDocumentText(documentTextBeginOffset, documentText.getLength());
    builder.finish(documentLoc + documentText.getLength());
}

//
// ## The Phases Together
//

TokenList lexSourceUnit(const SourceUnit& sourceUnit, TokenPool& pool, DiagnosticSink* sink)
{
    SLANG_RELEASE_ASSERT(sourceUnit.view);
    SLANG_RELEASE_ASSERT(sink);

    setLineStarts(sourceUnit.view->getSourceFile());
    reportIllFormedUTF8(sourceUnit.view->getContent(), sourceUnit.view->getRange().begin, sink);

    TokenList tokenList;
    scanTokens(sourceUnit, pool, sink, tokenList.tokens);
    matchBrackets(tokenList, pool, sink);
    assignOperatorFixity(tokenList, sink);
    return tokenList;
}

} // namespace SlangRemastered
