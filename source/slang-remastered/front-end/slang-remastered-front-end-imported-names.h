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

#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-rich-diagnostics-render.h"
#include "compiler-core/slang-source-loc.h"
#include "core/slang-common.h"
#include "core/slang-list.h"
#include "core/slang-string.h"
#include "slang/slang-diagnostic-infos.h"

namespace SlangRemastered
{

using Slang::DiagnosticInfo;
using Slang::DiagnosticNote;
using Slang::DiagnosticSpan;
using Slang::GenericDiagnostic;
using Slang::Index;
using Slang::List;
using Slang::SourceRange;
using Slang::String;
using Slang::UnownedStringSlice;

// No `.h` or `.cpp` file of the front end writes the next two names: the code that the
// build generates from the text template in `slang-remastered-diagnostics.cpp` does.
using Slang::Severity;
using Slang::StringBuilder;

// `Slang::Diagnostics` holds the `DiagnosticInfo` object of each diagnostic that
// `source/slang/slang-diagnostics.lua` defines. The front end has a namespace
// `Diagnostics` of its own, for its diagnostic structs, so the alias has another name.
namespace DiagnosticInfos = Slang::Diagnostics;

} // namespace SlangRemastered
