// slang-remastered-imported-diagnostic-names.h
#pragma once

///
/// This file is one of the three imported-names headers of the remastered front end:
/// the only files of the front end that may hold the text `Slang::`. It imports, into
/// the namespace `SlangRemastered`, the names with which files of the front end report
/// diagnostics: the diagnostic sink, the form in which a sink takes a diagnostic, and
/// the `DiagnosticInfo` objects of the diagnostics that the rest of the compiler
/// defines. `front-end.md` describes the imported-names headers.
///

#include "compiler-core/slang-core-diagnostics.h"
#include "compiler-core/slang-diagnostic-sink.h"
#include "compiler-core/slang-rich-diagnostics-render.h"
#include "slang/slang-diagnostic-infos.h"

namespace SlangRemastered
{

using Slang::DiagnosticInfo;
using Slang::DiagnosticNote;
using Slang::DiagnosticSink;
using Slang::DiagnosticSpan;
using Slang::GenericDiagnostic;

// The severity of a diagnostic, by which a universe of the checker tells an error from
// a warning. The code that the build generates from the text template in
// `slang-remastered-diagnostics.cpp` names it as well.
using Slang::Severity;

// `Slang::Diagnostics` holds the `DiagnosticInfo` object of each diagnostic that
// `source/slang/slang-diagnostics.lua` defines. The front end has a namespace
// `Diagnostics` of its own, for its diagnostic structs, so the alias has another name.
namespace DiagnosticInfos = Slang::Diagnostics;

// `Slang::LexerDiagnostics` holds the `DiagnosticInfo` object of each diagnostic that
// `source/compiler-core/slang-lexer-diagnostic-defs.h` defines. Those diagnostics have
// no diagnostic struct, so the lexer reports them with these objects.
namespace LexerDiagnosticInfos = Slang::LexerDiagnostics;

} // namespace SlangRemastered
