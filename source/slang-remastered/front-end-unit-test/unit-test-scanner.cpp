// unit-test-scanner.cpp

//
// This file tests the scanner, which `slang-remastered-scanner.h` declares: for a text,
// which lexeme the scanner scans from the start of the text, and for which texts it
// scans none.
//

#include "slang-remastered/front-end/lexer/slang-remastered-scanner.h"
#include "unit-test/slang-unit-test.h"

using Slang::UnownedStringSlice;
using SlangRemastered::LexemeKind;
using SlangRemastered::ScannedLexeme;
using SlangRemastered::tryScanLexeme;

/// Does the scanner scan, from the start of `text`, a lexeme of the kind `expectedKind`
/// whose `spelling` is the prefix of `text` that equals `expectedSpelling`?
///
static bool doesScannerScanLexemeFrom(
    UnownedStringSlice text,
    LexemeKind expectedKind,
    const char* expectedSpelling)
{
    ScannedLexeme lexeme;
    if (!tryScanLexeme(text, lexeme))
        return false;
    if (lexeme.kind != expectedKind)
        return false;

    // The `spelling` must be a prefix of `text`, and not an equal string elsewhere, so we
    // compare where it begins before we compare it with `expectedSpelling`. The second
    // comparison covers the length of the spelling as well as its characters.
    //
    if (lexeme.spelling.begin() != text.begin())
        return false;
    return lexeme.spelling == UnownedStringSlice(expectedSpelling);
}

/// Does the scanner scan, from the start of the NUL-terminated string `text`, a lexeme
/// of the kind `expectedKind` whose `spelling` is the prefix of `text` that equals
/// `expectedSpelling`?
///
/// The text that the scanner gets ends where the string ends.
///
static bool doesScannerScanLexemeFrom(
    const char* text,
    LexemeKind expectedKind,
    const char* expectedSpelling)
{
    return doesScannerScanLexemeFrom(UnownedStringSlice(text), expectedKind, expectedSpelling);
}

/// Does the scanner scan no lexeme from the start of `text`?
///
static bool doesScannerScanNoLexemeFrom(const char* text)
{
    ScannedLexeme lexeme;
    return !tryScanLexeme(UnownedStringSlice(text), lexeme);
}

/// Does the scanner leave the `ScannedLexeme` that its caller passes as it was when the
/// caller passes `text`?
///
static bool doesScannerLeaveOutLexemeUnalteredFor(const char* text)
{
    // We pass a `ScannedLexeme` whose spelling lies in a string of this function, and not in
    // `text`. A lexeme that the scanner stores has a spelling that is a part of `text`, so
    // the value that we pass differs from every lexeme that the scanner could store.
    //
    const UnownedStringSlice spellingBeforeCall = UnownedStringSlice::fromLiteral("\n");
    ScannedLexeme lexeme{LexemeKind::LineBreak, spellingBeforeCall};
    tryScanLexeme(UnownedStringSlice(text), lexeme);
    if (lexeme.kind != LexemeKind::LineBreak)
        return false;
    if (lexeme.spelling.begin() != spellingBeforeCall.begin())
        return false;
    return lexeme.spelling.end() == spellingBeforeCall.end();
}

// The test `scannerScansHorizontalSpace` checks that the scanner scans a run of spaces
// and horizontal tabs as one lexeme of horizontal whitespace, which ends before the
// first other character or at the end of the text.
//
SLANG_UNIT_TEST(scannerScansHorizontalSpace, NoRenderApi)
{
    SLANG_CHECK(doesScannerScanLexemeFrom(" ", LexemeKind::HorizontalSpace, " "));
    SLANG_CHECK(doesScannerScanLexemeFrom("\t", LexemeKind::HorizontalSpace, "\t"));
    SLANG_CHECK(doesScannerScanLexemeFrom(" \t\t  \t", LexemeKind::HorizontalSpace, " \t\t  \t"));

    SLANG_CHECK(doesScannerScanLexemeFrom("  x  ", LexemeKind::HorizontalSpace, "  "));
    SLANG_CHECK(doesScannerScanLexemeFrom("\t \n ", LexemeKind::HorizontalSpace, "\t "));

    // The other character can be one outside ASCII, here a no-break space (U+00A0), which
    // is two bytes in UTF-8.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom(" \t\xC2\xA0 ", LexemeKind::HorizontalSpace, " \t"));

    // The scanner eliminates no escaped line break, so the lexeme ends before a backslash
    // that a line feed follows, and does not go on with the space after the line feed.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom(" \\\n ", LexemeKind::HorizontalSpace, " "));
}

// The test `scannerScansLineBreaks` checks the three forms of a line break, and then
// where a line break ends: before a second line feed or carriage return that is not one
// line break with the first character, and before a character that is neither.
//
SLANG_UNIT_TEST(scannerScansLineBreaks, NoRenderApi)
{
    SLANG_CHECK(doesScannerScanLexemeFrom("\n", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\r", LexemeKind::LineBreak, "\r"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\r\n", LexemeKind::LineBreak, "\r\n"));

    // A line feed with a carriage return after it is not one line break, and neither
    // are two line feeds or two carriage returns.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("\n\r", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\n\n", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\r\r", LexemeKind::LineBreak, "\r"));

    // A carriage return is one line break with a line feed only when the line feed comes
    // directly after it.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("\r\r\n", LexemeKind::LineBreak, "\r"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\r \n", LexemeKind::LineBreak, "\r"));

    // A line break ends before the character that follows it.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("\n ", LexemeKind::LineBreak, "\n"));
    SLANG_CHECK(doesScannerScanLexemeFrom("\r\nx", LexemeKind::LineBreak, "\r\n"));
}

// The test `scannerScansLineAndDocLineComments` checks that a line comment or a
// documentation line comment extends to the end of its line, without the line break, or
// to the end of the text, and that the number of slashes that the comment begins with
// decides which of the two it is.
//
SLANG_UNIT_TEST(scannerScansLineAndDocLineComments, NoRenderApi)
{
    // A line comment ends before its line break, whichever form the line break has, and
    // at the end of the text.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("// text", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("// text\nnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("// text\r\nnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("// text\rnext", LexemeKind::LineComment, "// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("//", LexemeKind::LineComment, "//"));
    SLANG_CHECK(doesScannerScanLexemeFrom("//\n", LexemeKind::LineComment, "//"));

    // A line comment holds every character of its line after the slashes: the text of
    // a block comment, and a character outside ASCII, which is two bytes of the text here.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom(
        "// caf\xC3\xA9 /* */\n",
        LexemeKind::LineComment,
        "// caf\xC3\xA9 /* */"));

    // The scanner does not check that its text is well-formed UTF-8, so a line comment also
    // holds bytes that are part of no character. The first text has a byte that begins
    // no character. The second has a byte that begins a character of two bytes in
    // well-formed UTF-8, directly before the line break: a scanner that took that byte and
    // the next one as one character would take the line feed into the comment.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("// \x80\n", LexemeKind::LineComment, "// \x80"));
    SLANG_CHECK(doesScannerScanLexemeFrom("// \xC3\n", LexemeKind::LineComment, "// \xC3"));

    // The scanner eliminates no escaped line break, for the reason that the section "The
    // Scanner" of `lexer.md` gives, so a backslash at the end of a line comment does not
    // continue the comment onto the next line.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("// a \\\nb", LexemeKind::LineComment, "// a \\"));

    // Exactly three slashes begin a documentation line comment, whatever follows them: a
    // space, the end of the text, or another character. The test does not repeat, for a
    // documentation line comment, the checks above of where a comment ends and of what it
    // holds, because the scanner finds the end of a comment of either kind in the same way.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("/// text\n", LexemeKind::DocLineComment, "/// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("///", LexemeKind::DocLineComment, "///"));
    SLANG_CHECK(doesScannerScanLexemeFrom("///text", LexemeKind::DocLineComment, "///text"));

    // Four or more slashes begin a line comment, and so do exactly two slashes with three
    // slashes later in the comment.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("//// text", LexemeKind::LineComment, "//// text"));
    SLANG_CHECK(doesScannerScanLexemeFrom("//////////\n", LexemeKind::LineComment, "//////////"));
    SLANG_CHECK(doesScannerScanLexemeFrom("// /// text", LexemeKind::LineComment, "// /// text"));
}

// The test `scannerScansIdentifiersAndUnderscores` checks that an identifier extends to
// the first character that cannot continue one, or to the end of the text, and that a
// single underscore is an underscore and not an identifier.
//
SLANG_UNIT_TEST(scannerScansIdentifiersAndUnderscores, NoRenderApi)
{
    // An identifier begins with a letter or an underscore, and continues with letters,
    // digits, and underscores, in either case of a letter.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("a", LexemeKind::Identifier, "a"));
    SLANG_CHECK(doesScannerScanLexemeFrom("a1", LexemeKind::Identifier, "a1"));
    SLANG_CHECK(doesScannerScanLexemeFrom("Zz_09", LexemeKind::Identifier, "Zz_09"));
    SLANG_CHECK(doesScannerScanLexemeFrom("_a", LexemeKind::Identifier, "_a"));
    SLANG_CHECK(doesScannerScanLexemeFrom("_1", LexemeKind::Identifier, "_1"));
    SLANG_CHECK(doesScannerScanLexemeFrom("a_", LexemeKind::Identifier, "a_"));

    // An identifier ends before the first character that cannot continue one: a space, a
    // line break, an ASCII character that is neither a letter, a digit, nor an
    // underscore, and a character outside ASCII, which is two bytes of the text here.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("ab cd", LexemeKind::Identifier, "ab"));
    SLANG_CHECK(doesScannerScanLexemeFrom("ab\ncd", LexemeKind::Identifier, "ab"));
    SLANG_CHECK(doesScannerScanLexemeFrom("ab-cd", LexemeKind::Identifier, "ab"));
    SLANG_CHECK(doesScannerScanLexemeFrom("ab//cd", LexemeKind::Identifier, "ab"));
    SLANG_CHECK(doesScannerScanLexemeFrom("caf\xC3\xA9", LexemeKind::Identifier, "caf"));

    // A single underscore is an underscore, at the end of the text and before a
    // character that cannot continue an identifier.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("_", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerScanLexemeFrom("_ a", LexemeKind::Underscore, "_"));
    SLANG_CHECK(doesScannerScanLexemeFrom("_,", LexemeKind::Underscore, "_"));

    // Two or more underscores are an identifier, and not a sequence of underscores.
    //
    SLANG_CHECK(doesScannerScanLexemeFrom("__", LexemeKind::Identifier, "__"));
    SLANG_CHECK(doesScannerScanLexemeFrom("___ ", LexemeKind::Identifier, "___"));
}

// The test `scannerScansNoLexemeWhereNoneBegins` checks that the scanner scans nothing
// from an empty text, and nothing from a text that begins with no lexeme of a kind that
// the schema defines. For one text of each of those two sorts, it checks as well that
// the scanner leaves the `ScannedLexeme` that its caller passes as it was.
//
SLANG_UNIT_TEST(scannerScansNoLexemeWhereNoneBegins, NoRenderApi)
{
    SLANG_CHECK(doesScannerScanNoLexemeFrom(""));
    SLANG_CHECK(doesScannerLeaveOutLexemeUnalteredFor(""));

    // No lexeme of the lexical grammar begins with a backslash, so the scanner scans
    // nothing from a text that begins with one, whatever follows the backslash. The
    // scanner eliminates no escaped line break, so that holds as well when a line break
    // follows the backslash: a scanner that eliminated the backslash and the line feed
    // of the last text would scan the space after them.
    //
    SLANG_CHECK(doesScannerScanNoLexemeFrom("\\"));
    SLANG_CHECK(doesScannerLeaveOutLexemeUnalteredFor("\\"));
    SLANG_CHECK(doesScannerScanNoLexemeFrom("\\ \n"));
    SLANG_CHECK(doesScannerScanNoLexemeFrom("\\\n "));

    // A byte that is not an ASCII character begins no lexeme so far either. The first text
    // is a no-break space (U+00A0) in UTF-8, and the second is a byte that well-formed
    // UTF-8 does not begin a character with.
    //
    SLANG_CHECK(doesScannerScanNoLexemeFrom("\xC2\xA0"));
    SLANG_CHECK(doesScannerScanNoLexemeFrom("\x80"));

    // A digit begins no lexeme of a kind that the schema defines, although a digit can
    // continue an identifier. A change that makes the scanner scan numeric literals
    // revises these checks.
    //
    SLANG_CHECK(doesScannerScanNoLexemeFrom("1"));
    SLANG_CHECK(doesScannerScanNoLexemeFrom("1a"));

    // A slash begins a lexeme of a kind that the schema defines only when a second slash
    // follows it directly. A change that makes the scanner scan a lexeme that begins with
    // a slash and no second slash revises these checks.
    //
    SLANG_CHECK(doesScannerScanNoLexemeFrom("/"));
    SLANG_CHECK(doesScannerScanNoLexemeFrom("/ /"));
}

// The test `scannerTakesNoAccountOfBytesAfterItsText` checks, for several texts that are
// the start of a longer string, that the scanner scans the lexeme that the text alone
// begins with: the lexeme ends where the text ends, and it has the kind that the bytes of
// the text give it. In each case the byte that follows the text in memory would continue
// the lexeme, and for the texts of slashes it would change the kind of the lexeme as well.
//
SLANG_UNIT_TEST(scannerTakesNoAccountOfBytesAfterItsText, NoRenderApi)
{
    // The text is the first two of three spaces.
    //
    const char* const threeSpaces = "   ";
    SLANG_CHECK(doesScannerScanLexemeFrom(
        UnownedStringSlice(threeSpaces, threeSpaces + 2),
        LexemeKind::HorizontalSpace,
        "  "));

    // The text is a carriage return, and a line feed follows it in memory.
    //
    const char* const carriageReturnAndLineFeed = "\r\n";
    SLANG_CHECK(doesScannerScanLexemeFrom(
        UnownedStringSlice(carriageReturnAndLineFeed, carriageReturnAndLineFeed + 1),
        LexemeKind::LineBreak,
        "\r"));

    // The text is the first two of four slashes, and then the first three: the scanner
    // counts the slashes of the text alone, so the first text is a line comment and the
    // second is a documentation line comment.
    //
    const char* const fourSlashes = "////";
    SLANG_CHECK(doesScannerScanLexemeFrom(
        UnownedStringSlice(fourSlashes, fourSlashes + 2),
        LexemeKind::LineComment,
        "//"));
    SLANG_CHECK(doesScannerScanLexemeFrom(
        UnownedStringSlice(fourSlashes, fourSlashes + 3),
        LexemeKind::DocLineComment,
        "///"));
}

// The test `scannerScansALexemeOfEachKind` checks that the scanner scans a lexeme of
// every kind that the schema defines. `samples` holds, for each kind, a text that is one
// lexeme of that kind, so a change that adds a kind to the schema adds a sample, and the
// test fails while some kind has no sample.
//
SLANG_UNIT_TEST(scannerScansALexemeOfEachKind, NoRenderApi)
{
    struct Sample
    {
        LexemeKind kind;
        const char* text;
    };
    const Sample samples[] = {
        {LexemeKind::HorizontalSpace, " "},
        {LexemeKind::LineBreak, "\n"},
        {LexemeKind::LineComment, "//"},
        {LexemeKind::DocLineComment, "///"},
        {LexemeKind::Identifier, "a"},
        {LexemeKind::Underscore, "_"},
    };

    // We note the kind of each sample that the scanner scans, whole, as one lexeme of
    // that kind.
    //
    bool isKindScanned[uint32_t(LexemeKind::Count)] = {};
    for (const Sample& sample : samples)
    {
        const bool isSampleScanned =
            doesScannerScanLexemeFrom(sample.text, sample.kind, sample.text);
        SLANG_CHECK(isSampleScanned);
        if (!isSampleScanned)
            continue;
        isKindScanned[uint32_t(sample.kind)] = true;
    }

    // Every kind must be the kind of a sample that the scanner scanned. A failure of this
    // check does not name the kind: the kind is one that `samples` does not list, or one
    // whose sample failed the check above.
    //
    for (const bool isScanned : isKindScanned)
        SLANG_CHECK(isScanned);
}
