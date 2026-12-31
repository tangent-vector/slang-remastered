// slang-remastered-checker.h
#pragma once

///
/// This file declares the checking of the declarations of a module: the step that
/// computes the facts of the analyses, such as the type of each variable and of each
/// function. `checker.md` describes the step, and `../hir/hir.md` describes analyses and
/// the values that their results are.
///

#include "slang-remastered/front-end/checker/slang-remastered-compile-scope.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// Check the declarations of the module of `moduleBinding`.
///
/// The function runs each analysis for each declaration of the module that the analysis
/// is about, in the order of the declarations in the source text, and stores each
/// result in the analysis tables of `compileScope`. Afterward, the tables hold a
/// complete entry for each such analysis and declaration.
///
/// The function reports each error that an analysis finds to `sink`. An analysis whose
/// declaration has an error still has a result, in which the error value stands for
/// each part that the error concerns.
///
/// `moduleBinding` must be the binding of a module that `collectDeclarations` returned,
/// and the declarations of that module must exist for as long as `compileScope` does.
///
void checkDeclarations(
    CompileScope& compileScope,
    const DeclBinding* moduleBinding,
    DiagnosticSink* sink);

} // namespace SlangRemastered
