// slang-remastered-test-source-text.cpp
#include "slang-remastered-test-source-text.h"

#include "core/slang-string-util.h"

//
// # A Source Text for a Unit Test
//
// This file implements `TestSourceText`.
//
// A diagnostic sink does not keep the diagnostics that it receives: it writes each of
// them as text. To find out what was reported, we have the sink write the text in its
// machine-readable form, which has a fixed layout, and we read the diagnostics back from
// that text.
//

namespace SlangRemasteredTest
{

using Slang::DiagnosticSink;
using Slang::Index;
using Slang::Int;
using Slang::List;
using Slang::PathInfo;
using Slang::SourceFile;
using Slang::SourceLoc;
using Slang::StringUtil;
using Slang::UnownedStringSlice;

TestSourceText::TestSourceText(UnownedStringSlice text)
{
    // The source manager gives a source location to every byte of the content of a
    // source file, through a view of the file. One file and one view are enough for one
    // text.
    //
    m_sourceManager.initialize(nullptr, nullptr);
    SourceFile* sourceFile =
        m_sourceManager.createSourceFileWithString(PathInfo::makeUnknown(), text);
    m_sourceView = m_sourceManager.createSourceView(sourceFile, nullptr, SourceLoc());

    // A source file decodes content that it takes for UTF-16, and it drops a byte-order
    // mark. A test whose text the source file changed would read something other than
    // what it wrote, so we stop such a test here.
    //
    SLANG_RELEASE_ASSERT(getText() == text);

    // The sink writes the machine-readable form only for a diagnostic that it holds in
    // its structured form, so we also have it convert every diagnostic to that form. We
    // give the sink no writer, and it then keeps what it writes in `outputBuffer`.
    //
    m_sink.init(&m_sourceManager, nullptr);
    m_sink.setFlag(DiagnosticSink::Flag::AlwaysGenerateRichDiagnostics);
    m_sink.setFlag(DiagnosticSink::Flag::MachineReadableDiagnostics);
}

UnownedStringSlice TestSourceText::getText() const
{
    return m_sourceView->getContent();
}

SourceLoc TestSourceText::getLoc(Index offset) const
{
    SLANG_ASSERT(offset >= 0);
    SLANG_ASSERT(offset <= getText().getLength());
    return m_sourceView->getRange().begin + offset;
}

DiagnosticSink* TestSourceText::getSink()
{
    return &m_sink;
}

/// Get the integer that `text` holds in decimal digits.
///
/// `text` must hold an integer that fits the type `int`.
///
static int getInteger(UnownedStringSlice text)
{
    Int value = 0;
    const SlangResult result = StringUtil::parseInt(text, value);
    SLANG_RELEASE_ASSERT(SLANG_SUCCEEDED(result));
    return int(value);
}

List<ReportedDiagnostic> TestSourceText::getReportedDiagnostics() const
{
    // In the machine-readable form, a line holds eight fields with a tab between them:
    //
    //     E<ID> <severity> <file> <line> <column> <end line> <end column> <message>
    //
    // The sink writes such a line for each diagnostic and for each note of a diagnostic,
    // and further lines for the ranges of source text that a diagnostic or a note marks.
    //
    const Index kIDFieldIndex = 0;
    const Index kSeverityFieldIndex = 1;
    const Index kLineFieldIndex = 3;
    const Index kColumnFieldIndex = 4;
    const Index kMessageFieldIndex = 7;
    const Index kFieldCount = 8;

    List<ReportedDiagnostic> diagnostics;

    List<UnownedStringSlice> lines;
    StringUtil::calcLines(m_sink.outputBuffer.getUnownedSlice(), lines);
    for (const UnownedStringSlice& line : lines)
    {
        // The text ends with a line break, after which `calcLines` finds one more line,
        // which is empty.
        //
        if (line.getLength() == 0)
            continue;

        List<UnownedStringSlice> fields;
        StringUtil::split(line, '\t', fields);
        SLANG_RELEASE_ASSERT(fields.getCount() > kSeverityFieldIndex);

        // The line of a diagnostic or of a note has a severity in its second field. A
        // line for a range of source text has the word `span` or `note-span` there, and
        // we pass over it.
        //
        const UnownedStringSlice severity = fields[kSeverityFieldIndex];
        if (severity == UnownedStringSlice::fromLiteral("span"))
            continue;
        if (severity == UnownedStringSlice::fromLiteral("note-span"))
            continue;

        // A diagnostic and a note have a message, so their lines have every field. We
        // could not tell so of the line for a range, whose message can be empty:
        // `split` gives no slice for an empty field at the end of a line.
        //
        SLANG_RELEASE_ASSERT(fields.getCount() == kFieldCount);

        // The first field holds the ID after the letter `E`.
        //
        ReportedDiagnostic diagnostic;
        diagnostic.id = getInteger(fields[kIDFieldIndex].tail(1));
        diagnostic.line = getInteger(fields[kLineFieldIndex]);
        diagnostic.column = getInteger(fields[kColumnFieldIndex]);
        diagnostic.message = fields[kMessageFieldIndex];
        diagnostics.add(diagnostic);
    }
    return diagnostics;
}

} // namespace SlangRemasteredTest
