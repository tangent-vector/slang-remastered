// slang-remastered-front-end-imported-names.h
#pragma once

///
/// This file is the imported-names header of the remastered front end: the one file of
/// the front end that may hold the text `Slang::`. It imports, into the namespace
/// `SlangRemastered`, each name or nested namespace of the namespace `Slang` that a file
/// of the front end writes, with a using-declaration or a namespace alias. It includes
/// each allowed header that declares something that it imports, so that a file that
/// includes it needs no other header for an imported name. `front-end.md` defines the
/// term _allowed header_, and says what the declarations of this file record and which
/// uses of `Slang` outside this file a test reports.
///

#include "compiler-core/slang-source-loc.h"
#include "core/slang-common.h"
#include "core/slang-list.h"
#include "core/slang-string.h"

namespace SlangRemastered
{

using Slang::Index;
using Slang::List;
using Slang::SourceRange;
using Slang::String;
using Slang::UnownedStringSlice;

} // namespace SlangRemastered
