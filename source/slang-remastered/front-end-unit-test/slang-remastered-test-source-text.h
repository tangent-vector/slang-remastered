// slang-remastered-test-source-text.h
#pragma once

///
/// This file declares `TestSourceText`, with which a unit test gives a source text to a
/// part of the remastered front end and finds out which diagnostics that part reports
/// about the text.
///

#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-source-loc.h"
#include "core/slang-basic.h"

namespace SlangRemasteredTest
{

/// A diagnostic that a diagnostic sink has received, as a unit test sees it.
///
struct ReportedDiagnostic
{
    /// The ID of the diagnostic.
    ///
    int id;

    /// The line of the source location that the diagnostic was reported at. The first
    /// line of a text is line 1.
    ///
    int line;

    /// The column of that source location. The first character of a line is in column 1.
    ///
    int column;

    /// The message of the diagnostic.
    ///
    Slang::String message;
};

/// A source text for a unit test, with a diagnostic sink that keeps what is reported
/// about the text.
///
/// The text is the content of the one source file of a source manager that this object
/// owns. Every byte of the text therefore has a source location, and the sink can turn
/// the source location of a diagnostic into a line and a column.
///
class TestSourceText
{
public:
    /// Make a test source text that holds a copy of `text`.
    ///
    /// `text` must be a text that a source file holds as it is. A source file decodes
    /// its content when the content begins with a byte-order mark, and when the content
    /// has an even number of bytes and looks like UTF-16 because of a zero byte in it.
    /// A test that needs a zero byte in its text therefore gives the text an odd number
    /// of bytes.
    ///
    explicit TestSourceText(Slang::UnownedStringSlice text);

    /// Get the text.
    ///
    /// The returned slice is the copy that this object holds, and it is valid for as
    /// long as this object exists.
    ///
    Slang::UnownedStringSlice getText() const;

    /// Get the source location of the byte at `offset` in the text.
    ///
    /// `offset` is at least 0 and at most the length of the text.
    ///
    Slang::SourceLoc getLoc(Slang::Index offset) const;

    /// Get the diagnostic sink that keeps what is reported about the text.
    ///
    Slang::DiagnosticSink* getSink();

    /// Get the diagnostics that the sink has received, in the order in which it received
    /// them.
    ///
    /// A note that belongs to a diagnostic follows the diagnostic as an entry of its
    /// own, which has the ID of the diagnostic.
    ///
    Slang::List<ReportedDiagnostic> getReportedDiagnostics() const;

private:
    Slang::SourceManager m_sourceManager;
    Slang::SourceView* m_sourceView = nullptr;
    Slang::DiagnosticSink m_sink;
};

} // namespace SlangRemasteredTest
