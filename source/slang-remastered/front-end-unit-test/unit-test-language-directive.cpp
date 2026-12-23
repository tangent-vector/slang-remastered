// unit-test-language-directive.cpp

//
// This file tests `findLanguageDirectiveLine`, the language-directive scan of the lexer.
// The section "Language Directive" of the chapter on lexical structure of the
// specification, `spec/specification/lexical.md`, defines the language-directive line of
// a source unit by two steps, which the comments of this file call step 1 and step 2.
// Each test checks one part of what that section says.
//
// Every check of the tests calls one of two functions, which this file defines first:
// `doesScanFindLanguageDirectiveLine` for a text that has a language-directive line, and
// `doesScanFindNoLanguageDirectiveLine` for a text that has none.
//

#include "slang-remastered/front-end/lexer/slang-remastered-language-directive.h"
#include "unit-test/slang-unit-test.h"

#include <string.h>

using Slang::UnownedStringSlice;
using SlangRemastered::findLanguageDirectiveLine;

/// Does the scan find the language-directive line `line` in the text that consists of
/// `textBeforeLine`, `line`, and `textAfterLine`, in that order?
///
/// The line that the scan finds has to be the part of the text that `line` supplies.
/// Each of the three strings ends at its null character.
///
static bool doesScanFindLanguageDirectiveLine(
    const char* textBeforeLine,
    const char* line,
    const char* textAfterLine)
{
    Slang::String text;
    text.append(textBeforeLine);
    text.append(line);
    text.append(textAfterLine);
    const UnownedStringSlice textSlice = text.getUnownedSlice();

    UnownedStringSlice languageDirectiveLine;
    if (!findLanguageDirectiveLine(textSlice, languageDirectiveLine))
        return false;

    // `findLanguageDirectiveLine` promises to store the line as a part of the text, so we
    // compare the two ends of the slice with pointers into the text. A comparison of
    // characters would accept a slice of another string that holds the same characters.
    //
    const char* const lineBegin = textSlice.begin() + strlen(textBeforeLine);
    if (languageDirectiveLine.begin() != lineBegin)
        return false;
    return languageDirectiveLine.end() == lineBegin + strlen(line);
}

/// Does the scan find no language-directive line in `text`, and leave its output as it
/// was?
///
/// `text` is a slice so that a check can pass a default-constructed `UnownedStringSlice`,
/// which a string that ends at its null character cannot express.
///
static bool doesScanFindNoLanguageDirectiveLine(UnownedStringSlice text)
{
    // We give `findLanguageDirectiveLine` a slice of a string of our own, which it cannot
    // produce from `text`, so that the two ends of the slice show whether it stored a
    // line.
    //
    const UnownedStringSlice untouchedLine = UnownedStringSlice::fromLiteral("untouched");
    UnownedStringSlice languageDirectiveLine = untouchedLine;
    if (findLanguageDirectiveLine(text, languageDirectiveLine))
        return false;

    if (languageDirectiveLine.begin() != untouchedLine.begin())
        return false;
    return languageDirectiveLine.end() == untouchedLine.end();
}

/// Does the scan find no language-directive line in the string `text`, which ends at its
/// null character, and leave its output as it was?
///
static bool doesScanFindNoLanguageDirectiveLine(const char* text)
{
    return doesScanFindNoLanguageDirectiveLine(UnownedStringSlice(text));
}

// The test `languageDirectiveScanFindsLanguageDirectiveLineAtStartOfText` checks texts
// whose first line is the language-directive line.
//
SLANG_UNIT_TEST(languageDirectiveScanFindsLanguageDirectiveLineAtStartOfText, NoRenderApi)
{
    // The language-directive line ends at the end of the text, or before a line break of
    // any of the three forms.
    //
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language slang remastered", ""));
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("", "#language slang remastered", "\nmodule m;\n"));
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("", "#language slang remastered", "\rmodule m;\r"));
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("", "#language slang remastered", "\r\nmodule m;\r\n"));

    // The scan stores the whole of the language-directive line, whatever follows
    // `#language slang remastered` on it. A backslash at the end of the line is a
    // character of the line, and does not join the next line to it.
    //
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("", "#language slang remastered // A comment.", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language slang remastered \t", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language slang \\", "\nremastered\n"));

    // Step 2 accepts a horizontal tab after `#language`, as it accepts a space.
    //
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language\tslang\tremastered", "\n"));

    // The scan checks nothing on the line beyond what step 2 requires, so it finds a
    // language-directive line on which nothing follows `#language`, and one on which
    // other words follow it.
    //
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language", ""));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("", "#language another version", "\n"));
}

// The test `languageDirectiveScanSkipsBlankLinesAndCommentLines` checks step 1: the scan
// skips each blank line and each comment line that comes before the language-directive
// line.
//
SLANG_UNIT_TEST(languageDirectiveScanSkipsBlankLinesAndCommentLines, NoRenderApi)
{
    // The scan skips a line break at the start of the text, and a blank line, which holds
    // only spaces and horizontal tabs.
    //
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("\n", "#language slang remastered", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(" \t \n", "#language slang remastered", "\n"));

    // A comment line begins with two slashes, after any spaces and horizontal tabs. What
    // follows the two slashes does not matter: nothing at all, a third slash, bytes that
    // are not ASCII characters, or a backslash at the end of the line, which is a
    // character of the comment line and does not join the next line to it.
    //
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("// A comment.\n", "#language slang remastered", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(
        "\t // A comment.\n",
        "#language slang remastered",
        "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine("//\n", "#language slang remastered", "\n"));
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("/// A comment.\n", "#language slang remastered", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(
        "// caf\xC3\xA9 \xFF\n",
        "#language slang remastered",
        "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(
        "// A comment. \\\n",
        "#language slang remastered",
        "\n"));

    // The lines that the scan skips can end with either of the two forms of line break
    // that hold a carriage return.
    //
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(
        "// One.\r\n\r\n  // Two.\r\n\t\r\n",
        "#language slang remastered",
        "\r\n"));
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("// A comment.\r", "#language slang remastered", "\r"));
}

// The test `languageDirectiveScanFindsNoLanguageDirectiveLine` checks texts that have no
// language-directive line, for each of the two reasons that step 2 gives.
//
SLANG_UNIT_TEST(languageDirectiveScanFindsNoLanguageDirectiveLine, NoRenderApi)
{
    // Step 1 skips every line of these texts. The first is a default-constructed
    // `UnownedStringSlice`, whose `begin()` and `end()` are null.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine(UnownedStringSlice()));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine(""));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\n\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine(" \t"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("// #language slang remastered"));

    // In these texts, a line that step 1 does not skip comes before the line that begins
    // with `#language`. That earlier line holds a token, a block comment, a single slash,
    // a form feed, or a no-break space, which two bytes outside the ASCII range encode.
    // Neither of the last two is a space or a horizontal tab, so the line is not blank.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("module m;\n#language slang remastered\n"));
    SLANG_CHECK(
        doesScanFindNoLanguageDirectiveLine("/* A comment. */\n#language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("/ A comment.\n#language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\f\n#language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\xC2\xA0\n#language slang remastered\n"));

    // In these texts, a space or a horizontal tab comes before `#language` on its line,
    // so the line does not begin with `#language`.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine(" #language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\t#language slang remastered\n"));

    // In these texts, the first line begins with `#language`, and the character after
    // `#language` is neither a space nor a horizontal tab: it is a letter, a slash, or a
    // no-break space. The section of the specification marks the requirement that these
    // checks rest on as an open issue.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("#languages slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("#language// A comment.\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("#language\xC2\xA0slang remastered\n"));

    // In these texts, the first line begins with characters that are close to
    // `#language` and are not those characters.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("#Language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("#lang slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("# language slang remastered\n"));
}

// The test `languageDirectiveScanLeavesOutByteOrderMarkOnlyAtStartOfText` checks what
// the scan does with a byte-order mark, at the start of a text and elsewhere.
//
SLANG_UNIT_TEST(languageDirectiveScanLeavesOutByteOrderMarkOnlyAtStartOfText, NoRenderApi)
{
    // A byte-order mark at the start of a text is not a character of the first line. The
    // line after the mark can therefore be the language-directive line or a comment line,
    // and a text that holds only the mark has no language-directive line.
    //
    SLANG_CHECK(
        doesScanFindLanguageDirectiveLine("\xEF\xBB\xBF", "#language slang remastered", "\n"));
    SLANG_CHECK(doesScanFindLanguageDirectiveLine(
        "\xEF\xBB\xBF// A comment.\n",
        "#language slang remastered",
        "\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\xEF\xBB\xBF"));

    // A byte-order mark anywhere else is a character of its line. In the first of these
    // texts it keeps a line from being blank, and in the other two it keeps a line from
    // beginning with `#language`.
    //
    SLANG_CHECK(
        doesScanFindNoLanguageDirectiveLine("\n\xEF\xBB\xBF\n#language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine(
        "\xEF\xBB\xBF\xEF\xBB\xBF#language slang remastered\n"));
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\n\xEF\xBB\xBF#language slang remastered\n"));

    // The first two of the three bytes that encode a byte-order mark are not a mark, so
    // the scan leaves them in the first line.
    //
    SLANG_CHECK(doesScanFindNoLanguageDirectiveLine("\xEF\xBB#language slang remastered\n"));
}
