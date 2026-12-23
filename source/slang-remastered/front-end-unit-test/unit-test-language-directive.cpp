// unit-test-language-directive.cpp

//
// This file tests `findLanguageDirectiveLine`, the language-directive scan of the lexer,
// against the test vectors in `../front-end/lexer/language-directive-vectors.tsv`. A test
// vector is a text, with the answer that the scan must give for it, and the comment at
// the head of that file describes the format in which the file writes a vector.
//
// The file has two parts:
//
// - The functions whose names begin with `tryParse` and `tryDecode` read a test vector
//   from a line of the file.
// - The test `languageDirectiveScanGivesTheAnswerOfEachVector` runs the scan on the text
//   of each vector, and compares what the scan gives with the answer of the vector.
//

#include "core/slang-char-util.h"
#include "core/slang-io.h"
#include "core/slang-list.h"
#include "core/slang-string-util.h"
#include "slang-remastered/front-end/lexer/slang-remastered-language-directive.h"
#include "unit-test/slang-unit-test.h"

using Slang::Index;
using Slang::List;
using Slang::UnownedStringSlice;
using SlangRemastered::findLanguageDirectiveLine;

namespace
{

/// The path of the file of test vectors, from the root of the repository.
///
/// The test opens the file by this path, so it finds the file only when the executable
/// runs in the root of the repository.
///
const char kVectorsFilePath[] =
    "source/slang-remastered/front-end/lexer/language-directive-vectors.tsv";

/// A test vector of the language-directive scan: a text, with the answer that the scan
/// must give for it.
///
struct LanguageDirectiveVector
{
    /// The bytes of the text.
    ///
    List<char> text;

    /// Does the text have a directive line?
    ///
    bool hasDirectiveLine = false;

    /// The offset in the text of the first byte of the directive line.
    ///
    /// The field has a meaning only when `hasDirectiveLine` is true.
    ///
    Index directiveLineBegin = 0;

    /// The offset in the text of the byte after the last byte of the directive line.
    ///
    /// The field has a meaning only when `hasDirectiveLine` is true, and it is then at
    /// least `directiveLineBegin` and at most the length of the text.
    ///
    Index directiveLineEnd = 0;
};

/// Try to decode the text field of a test vector.
///
/// Returns `true` when `field` is in the form that the file of test vectors gives for a
/// text, and then stores the bytes of the text in `outText`, in place of what it held.
/// Returns `false` otherwise, and `outText` then holds bytes of no meaning.
///
bool tryDecodeVectorText(UnownedStringSlice field, List<char>& outText)
{
    outText.clear();

    // Each pass of the loop decodes one byte of the text, which the field writes as
    // itself or as an escape. `index` is the index in `field` of the first byte that no
    // pass has decoded yet.
    //
    const Index fieldLength = field.getLength();
    Index index = 0;
    while (index < fieldLength)
    {
        // A byte other than a backslash stands for itself. The format allows that only
        // for the bytes from 0x20 to 0x7E, so we reject every other byte. A byte above
        // 0x7F fails the first test where `char` is signed, and the second where it is
        // not.
        //
        const char byte = field[index];
        if (byte != '\\')
        {
            if (byte < 0x20)
                return false;
            if (byte > 0x7E)
                return false;
            outText.add(byte);
            index += 1;
            continue;
        }

        // A backslash begins an escape, and the byte after it says which escape. Four
        // of the five escapes are two bytes long.
        //
        if (index + 1 >= fieldLength)
            return false;
        switch (field[index + 1])
        {
        case 'n':
            outText.add('\n');
            index += 2;
            break;

        case 'r':
            outText.add('\r');
            index += 2;
            break;

        case 't':
            outText.add('\t');
            index += 2;
            break;

        case '\\':
            outText.add('\\');
            index += 2;
            break;

        // The escape `\xHH` is four bytes long. `getHexDigitValue` returns a negative
        // number for a character that is not a hexadecimal digit.
        //
        case 'x':
            {
                if (index + 3 >= fieldLength)
                    return false;
                const int highDigitValue = Slang::CharUtil::getHexDigitValue(field[index + 2]);
                if (highDigitValue < 0)
                    return false;
                const int lowDigitValue = Slang::CharUtil::getHexDigitValue(field[index + 3]);
                if (lowDigitValue < 0)
                    return false;
                outText.add(char(highDigitValue * 16 + lowDigitValue));
                index += 4;
                break;
            }

        // The format has no other escape.
        //
        default:
            return false;
        }
    }
    return true;
}

/// Try to parse an offset of the answer field of a test vector.
///
/// Returns `true` when `digits` consists of one to nine decimal digits, and then stores
/// the number that they write in `outOffset`. Returns `false` otherwise. No text of a
/// vector is long enough for an offset of ten digits, and the limit keeps the number
/// within the range of `Index`.
///
bool tryParseVectorOffset(UnownedStringSlice digits, Index& outOffset)
{
    const Index digitCount = digits.getLength();
    if (digitCount < 1)
        return false;
    if (digitCount > 9)
        return false;

    // `getDecimalDigitValue` returns a negative number for a character that is not a
    // decimal digit.
    //
    Index offset = 0;
    for (Index digitIndex = 0; digitIndex < digitCount; ++digitIndex)
    {
        const int digitValue = Slang::CharUtil::getDecimalDigitValue(digits[digitIndex]);
        if (digitValue < 0)
            return false;
        offset = offset * 10 + digitValue;
    }
    outOffset = offset;
    return true;
}

/// Try to parse the answer field of a test vector.
///
/// Returns `true` when `field` is `none`, or has the form `<begin>-<end>` with `<begin>`
/// at most `<end>`, and then stores the answer in the three fields of `ioVector` that
/// hold it. Returns `false` otherwise.
///
bool tryParseVectorAnswer(UnownedStringSlice field, LanguageDirectiveVector& ioVector)
{
    if (field == UnownedStringSlice::fromLiteral("none"))
    {
        ioVector.hasDirectiveLine = false;
        return true;
    }

    // Every other answer consists of two offsets with a hyphen between them. An offset
    // holds no hyphen, so the field then divides at hyphens into exactly two parts.
    //
    List<UnownedStringSlice> offsets;
    Slang::StringUtil::split(field, '-', offsets);
    if (offsets.getCount() != 2)
        return false;
    if (!tryParseVectorOffset(offsets[0], ioVector.directiveLineBegin))
        return false;
    if (!tryParseVectorOffset(offsets[1], ioVector.directiveLineEnd))
        return false;
    if (ioVector.directiveLineBegin > ioVector.directiveLineEnd)
        return false;
    ioVector.hasDirectiveLine = true;
    return true;
}

/// Try to parse a test vector from a line of the file of test vectors.
///
/// `line` is a line of the file that is not empty and that does not begin with `#`,
/// without the line break that ends it.
///
/// Returns `true` when `line` is a test vector in the format that the head of the file
/// describes, and when the directive line of its answer, if it has one, lies within its
/// text. The function then stores the vector in `outVector`. Returns `false` otherwise,
/// and `outVector` then holds a vector of no meaning.
///
bool tryParseVector(UnownedStringSlice line, LanguageDirectiveVector& outVector)
{
    // A vector has three fields, with one horizontal tab between a field and the next.
    // The third field is a description for a person to read, so we do not parse it.
    //
    List<UnownedStringSlice> fields;
    Slang::StringUtil::split(line, '\t', fields);
    if (fields.getCount() != 3)
        return false;

    if (!tryParseVectorAnswer(fields[0], outVector))
        return false;
    if (!tryDecodeVectorText(fields[1], outVector.text))
        return false;

    // The answer was parsed before the text was known, so we check here that the
    // directive line that it gives ends within the text.
    //
    if (outVector.hasDirectiveLine)
    {
        if (outVector.directiveLineEnd > outVector.text.getCount())
            return false;
    }
    return true;
}

/// Are `left` and `right` the same part of one text?
///
/// The two slices are the same part when they begin at the same byte and end at the same
/// byte. Two slices that hold equal characters at different addresses are not the same
/// part.
///
bool areSlicesSamePartOfText(UnownedStringSlice left, UnownedStringSlice right)
{
    if (left.begin() != right.begin())
        return false;
    return left.end() == right.end();
}

/// Report to the test reporter the result of a check of the line `lineNumber` of the
/// file of test vectors.
///
/// `checkText` says what the check tests. The reporter gets the path of the file and
/// `lineNumber` as the location of the check, so that the output of a failed check
/// leads to the vector that failed it.
///
void reportVectorCheck(bool checkSucceeded, const char* checkText, Index lineNumber)
{
    getTestReporter()
        ->addResultWithLocation(checkSucceeded, checkText, kVectorsFilePath, int(lineNumber));
}

} // namespace

// The test `languageDirectiveScanGivesTheAnswerOfEachVector` runs
// `findLanguageDirectiveLine` on the text of each test vector of the file, and checks
// what the function gives against the answer of the vector. It also checks that each
// line of the file that should hold a vector does hold one, and that the file holds at
// least one vector, so that a file that the test cannot read as vectors fails the test.
//
SLANG_UNIT_TEST(languageDirectiveScanGivesTheAnswerOfEachVector, NoRenderApi)
{
    // The test cannot go on without the file, so it aborts when it cannot read the file.
    // The likeliest reason is that the executable does not run in the root of the
    // repository, from which `kVectorsFilePath` leads to the file.
    //
    Slang::String fileText;
    SLANG_CHECK_ABORT(SLANG_SUCCEEDED(Slang::File::readAllText(kVectorsFilePath, fileText)));

    Index vectorCount = 0;
    Index lineNumber = 0;
    for (const UnownedStringSlice& line : Slang::LineParser(fileText.getUnownedSlice()))
    {
        lineNumber += 1;

        // A line that is empty, and a line that begins with `#`, holds no vector.
        //
        if (line.getLength() == 0)
            continue;
        if (line[0] == '#')
            continue;

        LanguageDirectiveVector vector;
        const bool lineIsVector = tryParseVector(line, vector);
        reportVectorCheck(lineIsVector, "the line is a well-formed test vector", lineNumber);
        if (!lineIsVector)
            continue;
        vectorCount += 1;

        // We give the function a slice that it could not have produced from the text, so
        // that the test can tell whether the function stored a line.
        //
        const UnownedStringSlice text(vector.text.getBuffer(), size_t(vector.text.getCount()));
        const UnownedStringSlice untouchedLine = UnownedStringSlice::fromLiteral("untouched");
        UnownedStringSlice directiveLine = untouchedLine;
        const bool foundDirectiveLine = findLanguageDirectiveLine(text, directiveLine);

        reportVectorCheck(
            foundDirectiveLine == vector.hasDirectiveLine,
            "the scan finds a directive line exactly when the vector has one",
            lineNumber);
        if (foundDirectiveLine != vector.hasDirectiveLine)
            continue;

        // The function promises to leave `outDirectiveLine` as it was when it finds no
        // directive line.
        //
        if (!foundDirectiveLine)
        {
            reportVectorCheck(
                areSlicesSamePartOfText(directiveLine, untouchedLine),
                "a scan that finds no directive line stores no line",
                lineNumber);
            continue;
        }

        // The function promises to store the directive line as a part of the text, and
        // the two offsets of the vector say which part.
        //
        const UnownedStringSlice expectedDirectiveLine(
            text.begin() + vector.directiveLineBegin,
            text.begin() + vector.directiveLineEnd);
        reportVectorCheck(
            areSlicesSamePartOfText(directiveLine, expectedDirectiveLine),
            "the directive line begins and ends at the offsets of the vector",
            lineNumber);
    }

    SLANG_CHECK(vectorCount > 0);
}
