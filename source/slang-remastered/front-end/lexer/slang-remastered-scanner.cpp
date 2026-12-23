// slang-remastered-scanner.cpp
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"

#include "core/slang-char-util.h"

//
// # The Scanner
//
// This file implements the scanner, which reads the lexeme at the start of a text.
//
// The lexical grammar of the specification, in `spec/specification/lexical.md`, defines
// the lexemes, and the scanner follows that grammar production by production. We divide
// the work among functions by the productions of the grammar:
//
// - A function whose name begins with `scan` implements the productions that the first
//   comment in its body quotes. It reads a lexeme that those productions match, from a
//   text that is known to begin with such a lexeme.
// - `tryScanLexeme` finds out, from the first characters of a text, which of those
//   functions reads the lexeme that the text begins with, and calls that function.
//
// Punctuation and operators are the exception to that division. The grammar gives each
// of them as a spelling, so one function, `tryScanPunctuationOrOperator`, reads all of
// them: it looks for the spelling in a table that the build generates from the schema
// of the lexemes, `lexeme-defs.lua`.
//
// Where the grammar lets lexemes of several lengths begin at the start of a text, the
// scanner reads the longest of them, as the specification requires.
//

namespace SlangRemastered
{

using Slang::CharUtil;
using Slang::Index;
using Slang::UnownedStringSlice;

/// Get the length, in bytes, of the run of characters at the start of `text` that
/// satisfy `isInRun`.
///
/// The run ends before the first character that does not satisfy `isInRun`, or at the
/// end of `text`. `isInRun` decides by one byte, so it can only distinguish among ASCII
/// characters.
///
static Index getRunLength(UnownedStringSlice text, bool (*isInRun)(char))
{
    const Index textLength = text.getLength();
    for (Index length = 0; length < textLength; ++length)
    {
        if (!isInRun(text[length]))
            return length;
    }
    return textLength;
}

//
// ## Whitespace
//

/// Is `character` a character of horizontal space?
///
static bool isHorizontalSpaceCharacter(char character)
{
    return character == ' ' || character == '\t';
}

/// Read the horizontal space at the start of `text`.
///
/// `text` must begin with a character of horizontal space.
///
static ScannedLexeme scanHorizontalSpace(UnownedStringSlice text)
{
    // The production is:
    //
    //     HorizontalSpace => (` ` | `\t`)+
    //
    // The longest lexeme that the production matches is the whole run of spaces and
    // horizontal tabs at the start of the text.
    //
    const Index length = getRunLength(text, isHorizontalSpaceCharacter);
    SLANG_ASSERT(length > 0);
    return ScannedLexeme{LexemeKind::HorizontalSpace, text.head(length)};
}

/// Is `character` a character that a line break can begin with?
///
static bool isLineBreakStart(char character)
{
    return character == '\n' || character == '\r';
}

/// Read the line break at the start of `text`.
///
/// `text` must begin with a line feed or with a carriage return.
///
static ScannedLexeme scanLineBreak(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LineBreak => `\n`
    //               => `\r`
    //               => `\r` `\n`
    //
    // The only line break of two characters is a carriage return with a line feed
    // directly after it, and it is the longest lexeme where a text begins with those
    // two characters. In every other case the line break is the first character alone.
    // In particular, a line feed with a carriage return after it is two line breaks.
    //
    SLANG_ASSERT(isLineBreakStart(text[0]));
    Index length = 1;
    if (text.startsWith(UnownedStringSlice::fromLiteral("\r\n")))
        length = 2;
    return ScannedLexeme{LexemeKind::LineBreak, text.head(length)};
}

//
// ## Comments
//

/// Is `character` a slash?
///
static bool isSlash(char character)
{
    return character == '/';
}

/// Is `character` a character that a line comment can hold?
///
static bool isLineCommentCharacter(char character)
{
    return !isLineBreakStart(character);
}

/// Read the line comment or the documentation line comment at the start of `text`.
///
/// `text` must begin with two slashes.
///
static ScannedLexeme scanLineOrDocLineComment(UnownedStringSlice text)
{
    // The productions are:
    //
    //     LineComment => `//` LineCommentBody?
    //                 => `////` LineCommentItem*
    //
    //     DocLineComment => `///` LineCommentBody?
    //
    //     LineCommentBody => (LineCommentItem - `/`) LineCommentItem*
    //
    //     LineCommentItem => UnicodeScalar - LineBreak
    //
    // Whichever production applies, the longest lexeme that it matches runs to the first
    // character that a line break can begin with, or to the end of the text. We can find
    // that character one byte at a time, because in the UTF-8 encoding no byte of a
    // character outside ASCII equals a line feed or a carriage return.
    //
    const Index length = getRunLength(text, isLineCommentCharacter);

    // The productions differ in the number of slashes that the comment begins with: a
    // comment that begins with exactly three slashes is a documentation line comment,
    // and every other comment is a line comment.
    //
    const Index leadingSlashCount = getRunLength(text, isSlash);
    SLANG_ASSERT(leadingSlashCount >= 2);
    LexemeKind kind = LexemeKind::LineComment;
    if (leadingSlashCount == 3)
        kind = LexemeKind::DocLineComment;

    return ScannedLexeme{kind, text.head(length)};
}

//
// ## Identifiers
//

/// Is `character` a character that an identifier can begin with?
///
static bool isIdentifierStart(char character)
{
    // The production is:
    //
    //     IdentifierStart => [A-Za-z_]
    //
    if (CharUtil::isAlpha(character))
        return true;
    return character == '_';
}

/// Is `character` a character that an identifier can continue with?
///
static bool isIdentifierContinue(char character)
{
    // The productions are:
    //
    //     IdentifierContinue => IdentifierStart
    //                        => [0-9]
    //
    if (isIdentifierStart(character))
        return true;
    return CharUtil::isDigit(character);
}

/// Read the identifier or the underscore at the start of `text`.
///
/// `text` must begin with a character that an identifier can begin with.
///
static ScannedLexeme scanIdentifierOrUnderscore(UnownedStringSlice text)
{
    // The productions are:
    //
    //     Identifier => (IdentifierStart IdentifierContinue*) - `_`
    //
    //     Punctuation => `_`
    //
    // Between them, the two productions match every sequence of one `IdentifierStart`
    // and any number of `IdentifierContinue`. The longest lexeme that they match is
    // therefore the whole run of characters that an identifier can continue with. The
    // run includes the first character of the text, because every `IdentifierStart` is
    // an `IdentifierContinue`.
    //
    SLANG_ASSERT(isIdentifierStart(text[0]));
    const Index length = getRunLength(text, isIdentifierContinue);
    const UnownedStringSlice spelling = text.head(length);

    // The two productions divide those sequences by one test: a lexeme that is exactly
    // `_` is an underscore, and every other lexeme is an identifier.
    //
    LexemeKind kind = LexemeKind::Identifier;
    if (spelling == UnownedStringSlice::fromLiteral("_"))
        kind = LexemeKind::Underscore;

    return ScannedLexeme{kind, spelling};
}

//
// ## Punctuation and Operators
//

/// A *fixed spelling* is the one spelling that every lexeme of a lexeme kind has, for a
/// kind that the scanner reads by its spelling.
///
struct FixedSpelling
{
    /// The characters of the spelling, with a zero byte after the last of them.
    ///
    const char* characters;

    /// The number of characters of the spelling.
    ///
    Index length;

    /// The lexeme kind whose lexemes have the spelling.
    ///
    LexemeKind kind;
};

// clang-format off
/// The fixed spellings, which are those of the punctuation and the operators that the
/// schema says are read by their spelling.
///
/// A longer fixed spelling comes before every shorter one.
///
static constexpr FixedSpelling kFixedSpellings[] = {
#if 0 // FIDDLE TEMPLATE:
% local schema = require("source/slang-remastered/front-end/lexer/lexeme-defs.lua")
% for _, kind in ipairs(schema.fixedSpellings) do
    {$(string.format("%q", kind.spelling)), $(#kind.spelling), LexemeKind::$(kind.name)},
% end
#else // FIDDLE OUTPUT:
#define FIDDLE_GENERATED_OUTPUT_ID 0
#include "slang-remastered/front-end/lexer/slang-remastered-scanner.cpp.fiddle"
#endif // FIDDLE END
};
// clang-format on

/// Read the punctuation or the operator at the start of `text`, if `text` begins with a
/// fixed spelling.
///
/// Returns `true` when `text` begins with a fixed spelling, and then stores the lexeme
/// in `outLexeme`. Returns `false` otherwise, and then leaves `outLexeme` as it was.
///
static bool tryScanPunctuationOrOperator(UnownedStringSlice text, ScannedLexeme& outLexeme)
{
    // Each alternative of the productions `Punctuation` and `Operator` is one spelling,
    // and `kFixedSpellings` holds those spellings, apart from the underscore, which
    // `scanIdentifierOrUnderscore` reads.
    //
    // The longest lexeme that the alternatives match is the longest fixed spelling that
    // the text begins with. A longer fixed spelling comes before every shorter one in
    // the table, so that spelling is the first one in the table that the text begins
    // with.
    //
    for (const FixedSpelling& fixedSpelling : kFixedSpellings)
    {
        const UnownedStringSlice spelling(fixedSpelling.characters, fixedSpelling.length);
        if (!text.startsWith(spelling))
            continue;

        outLexeme = ScannedLexeme{fixedSpelling.kind, text.head(fixedSpelling.length)};
        return true;
    }

    // When execution reaches this point, the text begins with no fixed spelling.
    //
    return false;
}

//
// ## Choosing the Lexeme Kind
//

bool tryScanLexeme(UnownedStringSlice text, ScannedLexeme& outLexeme)
{
    // An empty text begins with no lexeme.
    //
    if (text.getLength() == 0)
        return false;

    // We try the lexeme kinds in the order in which the lexical grammar gives them:
    // trivia, then identifiers, then punctuation and operators.
    //
    // The order matters for one pair of kinds. A text that begins with two slashes
    // begins with a comment, and it also begins with the fixed spelling of the operator
    // `/`. The comment is the longer of the two lexemes, so it is the one to read, and
    // the test for a comment comes before the search for a fixed spelling.
    //
    const char firstCharacter = text[0];
    if (isHorizontalSpaceCharacter(firstCharacter))
    {
        outLexeme = scanHorizontalSpace(text);
        return true;
    }
    if (isLineBreakStart(firstCharacter))
    {
        outLexeme = scanLineBreak(text);
        return true;
    }
    if (text.startsWith(UnownedStringSlice::fromLiteral("//")))
    {
        outLexeme = scanLineOrDocLineComment(text);
        return true;
    }
    if (isIdentifierStart(firstCharacter))
    {
        outLexeme = scanIdentifierOrUnderscore(text);
        return true;
    }

    // When execution reaches this point, the text begins with punctuation, with an
    // operator, or with no lexeme of a kind that the schema defines.
    //
    return tryScanPunctuationOrOperator(text, outLexeme);
}

} // namespace SlangRemastered
