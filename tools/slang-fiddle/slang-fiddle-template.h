// slang-fiddle-template.h
#pragma once

#include "compiler-core/slang-source-loc.h"
#include "core/slang-list.h"
#include "core/slang-string.h"
#include "slang-fiddle-diagnostics.h"

namespace fiddle
{
using namespace Slang;

class TextTemplateStmt : public RefObject
{
public:
};

class TextTemplateScriptStmt : public TextTemplateStmt
{
public:
    UnownedStringSlice scriptSource;
};

class TextTemplateRawStmt : public TextTemplateStmt
{
public:
    // TODO(tfoley): Add a `SourceLoc` here, so
    // that we can emit approriate `#line` directives
    // to the output...

    UnownedStringSlice text;
};

class TextTemplateSpliceStmt : public TextTemplateStmt
{
public:
    UnownedStringSlice scriptExprSource;
};

class TextTemplateSeqStmt : public TextTemplateStmt
{
public:
    List<RefPtr<TextTemplateStmt>> stmts;
};

class TextTemplate : public RefObject
{
public:
    /// ID of this template within the enclosing file
    Index id;

    UnownedStringSlice templateStartLine;
    UnownedStringSlice outputStartLine;
    UnownedStringSlice endLine;

    UnownedStringSlice templateSource;
    UnownedStringSlice existingOutputContent;

    RefPtr<TextTemplateStmt> body;
};

class TextTemplateFile : public RefObject
{
public:
    SourceLoc loc;
    UnownedStringSlice originalFileContent;
    List<RefPtr<TextTemplate>> textTemplates;
};

RefPtr<TextTemplateFile> parseTextTemplateFile(SourceView* inputSourceView, DiagnosticSink* sink);

void generateTextTemplateOutputs(
    String originalFileName,
    TextTemplateFile* file,
    StringBuilder& builder,
    DiagnosticSink* sink);

String generateModifiedInputFileForTextTemplates(
    String templateOutputFileName,
    TextTemplateFile* file,
    DiagnosticSink* sink);

/// Diagnose each appearance of the name `FIDDLE` outside of a template marker in a file.
///
/// This function is for an input file of a run with the `--templates-only`
/// option. It diagnoses an error to `sink` for each such appearance in the
/// text of `inputSourceView`, and the error says that Fiddle does not scrape
/// the file because that option was specified.
///
/// A *word* is a sequence of identifier characters that has no identifier
/// character directly before it or directly after it. The identifier
/// characters are the letters of the ASCII alphabet, the digits, and the
/// underscore. The name `FIDDLE` *appears* wherever a word consists of
/// exactly the characters `FIDDLE`. The three *template markers* are
/// `FIDDLE TEMPLATE`, `FIDDLE OUTPUT`, and `FIDDLE END`, and an appearance
/// of the name is *outside of a template marker* unless one of them starts
/// at that word.
///
/// An invocation of the `FIDDLE()` macro is such an appearance when the six
/// characters of the name stand together in the text. So is a mention of
/// the name in a comment, in a string literal, or in the body of a text
/// template, because this function searches the text of the file and does
/// not tokenize it. For the same reason, this function does not find a name
/// that a backslash at the end of a line splits in two, which the lexer
/// reads as one identifier.
///
void diagnoseFiddleMacroNameOutsideTemplateMarker(
    SourceView* inputSourceView,
    DiagnosticSink* sink);
} // namespace fiddle
