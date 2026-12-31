// slang-remastered-tool-support.h
#ifndef SLANG_REMASTERED_TOOL_SUPPORT_H
#define SLANG_REMASTERED_TOOL_SUPPORT_H

///
/// # What the Command-Line Tools of the Remastered Front End Share
///
/// The command-line tools `slang-remastered-dump` and `slang-remastered-ir-dump` take
/// the same kinds of argument and write to the same streams. This file declares what
/// both of them use:
///
/// - `LoadedSourceFile` is a source file that a tool has read into a source manager.
/// - `collectSourceFilePaths` and `collectSourceFilePathsOfEach` find the source files
///   that the paths of a command line stand for.
/// - `writeDiagnostics` and `writeDumpAndDiagnostics` write the output of a mode that
///   shows one file.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-source-loc-names.h"

namespace SlangRemastered
{

/// A source file that a tool has read, with the source manager that holds its text and
/// the sink that collects the diagnostics about it.
///
struct LoadedSourceFile
{
    SourceManager sourceManager;
    DiagnosticSink sink;

    /// The source view of the file, once `load` has succeeded.
    ///
    /// The content of the view is the text of the file as the front end sees it. The
    /// source manager makes that text of the bytes of the file: it removes a byte-order
    /// mark, and decodes a file that it judges to be in an encoding other than UTF-8.
    ///
    SourceView* sourceView = nullptr;

    /// Read the file at `path` into the source manager. Returns a failure when the file
    /// cannot be read.
    ///
    SlangResult load(const String& path);
};

/// Append to `outFilePaths` the paths of the source files that `path` stands for.
///
/// A path that names a file stands for that file, whatever its extension. A path that
/// names a directory stands for each `.slang` file that the directory holds at any
/// depth.
///
/// Returns `false` when `path` names neither a file nor a directory, and when the
/// entries of the directory, or of a directory that it holds at any depth, cannot be
/// listed. In the second case, the function has appended the paths of the files that it
/// did find.
///
bool collectSourceFilePaths(const String& path, List<String>& outFilePaths);

/// Append to `outFilePaths` the paths of the source files that each path of `paths`
/// stands for, as `collectSourceFilePaths` finds them.
///
/// Writes a message to standard error for each path of `paths` for which
/// `collectSourceFilePaths` returns `false`, and returns the number of those paths.
///
Index collectSourceFilePathsOfEach(const List<String>& paths, List<String>& outFilePaths);

/// Write the diagnostics that `sink` holds to standard error.
///
void writeDiagnostics(const DiagnosticSink& sink);

/// Write `dump` to standard output, and then the diagnostics that `sink` holds to
/// standard error.
///
/// The two go to different streams, so that a caller of the tool can take either
/// without the other.
///
void writeDumpAndDiagnostics(const StringBuilder& dump, const DiagnosticSink& sink);

} // namespace SlangRemastered

#endif
