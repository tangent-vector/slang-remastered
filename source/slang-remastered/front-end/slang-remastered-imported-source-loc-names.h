// slang-remastered-imported-source-loc-names.h
#pragma once

///
/// This file is one of the three imported-names headers of the remastered front end:
/// the only files of the front end that may hold the text `Slang::`. It imports, into
/// the namespace `SlangRemastered`, the names of `source/compiler-core/` with which files
/// of the front end refer to source text: source locations, the source files, source
/// views, and source manager that give a source location its meaning, and the record
/// of where the text of a source file came from. `front-end.md`
/// describes the imported-names headers.
///

#include "compiler-core/slang-source-loc.h"

namespace SlangRemastered
{

using Slang::PathInfo;
using Slang::SourceFile;
using Slang::SourceLoc;
using Slang::SourceManager;
using Slang::SourceRange;
using Slang::SourceView;

} // namespace SlangRemastered
