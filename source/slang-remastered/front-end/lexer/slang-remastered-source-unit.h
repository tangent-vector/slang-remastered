// slang-remastered-source-unit.h
#pragma once

///
/// This file declares the form in which the caller of the remastered front end gives the
/// front end a source unit.
///
/// A source unit is a *document*, some parts of which are source code. Each such part is
/// a *code block*, and the text outside the code blocks is *document text*, which the
/// language does not read. A plain source file is a document that is one code block,
/// and a literate source file, in which code blocks stand between passages of prose, is
/// the general case. The source unit is the whole document, with its code blocks as
/// ranges of it, and not the code taken out of the document, so that a source location
/// in a code block is a location in the file that a programmer edits.
///

#include "slang-remastered/front-end/slang-remastered-imported-core-names.h"
#include "slang-remastered/front-end/slang-remastered-imported-source-loc-names.h"

namespace SlangRemastered
{

/// A code block of a source unit, as a range of the bytes of the document.
///
struct CodeBlock
{
    /// The offset in the document of the first byte of the code block.
    ///
    uint32_t beginOffset;

    /// The offset in the document of the byte after the last byte of the code block.
    ///
    uint32_t endOffset;
};

/// A source unit: a document, and the code blocks in it.
///
struct SourceUnit
{
    /// The source view of the document, which gives the text of the document and the
    /// source location of each of its bytes.
    ///
    /// The text is in the UTF-8 encoding, and it does not begin with the byte-order mark
    /// of its file: the source manager decodes the bytes of a file, and removes the mark,
    /// when it makes the text of a source file.
    ///
    SourceView* view = nullptr;

    /// The code blocks of the document, in ascending order of their offsets.
    ///
    /// No two code blocks overlap, and each lies within the text of the document.
    ///
    List<CodeBlock> codeBlocks;
};

/// Make the source unit of a plain source file: a document that is one code block.
///
inline SourceUnit makePlainSourceUnit(SourceView* view)
{
    SourceUnit sourceUnit;
    sourceUnit.view = view;
    sourceUnit.codeBlocks.add(CodeBlock{0, uint32_t(view->getContent().getLength())});
    return sourceUnit;
}

} // namespace SlangRemastered
