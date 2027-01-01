// slang-module-ir-pipeline.h
#pragma once

///
/// This file declares the *per-module IR pipeline*: the passes that run on the IR of a
/// module once a front end has lowered the module, and before the module is linked into
/// a program.
///
/// The pipeline does two things. It brings the IR into the form that linking and the back
/// end expect, by lowering error handling and `defer`, constructing SSA form, and inlining
/// the calls that must be inlined early. It also reports the mistakes in the source code
/// that only an analysis of the IR finds, such as a use of a variable that may have no
/// value, or a function that can end without returning one.
///
/// Every front end runs the pipeline on the IR that it generates, so that each of those
/// mistakes is reported by the same code whichever front end compiled the module.
///

#include "slang-compiler-options.h"
#include "slang.h"

namespace Slang
{

struct IRModule;
class DiagnosticSink;

/// The steps of the per-module IR pipeline that only the front end that lowered a module
/// can carry out.
///
/// The pipeline calls each step at a fixed place among its passes. A front end that has
/// nothing to do for a step keeps the definition of the step that does nothing.
///
struct ModuleIRPipelineFrontEndSteps
{
    /// Run the work that the front end has for `module` once the pipeline has lowered
    /// every `defer` statement, so that the code that a scope defers stands before each
    /// `return` that leaves the scope.
    ///
    virtual void runAfterLoweringOfDefer(IRModule* module) { SLANG_UNUSED(module); }

    /// Insert into `module` the stores from which a debugger reads the values of the
    /// local variables of the source code.
    ///
    /// The pipeline calls this step while each local variable is still a variable of the
    /// IR, before it constructs SSA form.
    ///
    virtual void insertDebugValueStores(IRModule* module) { SLANG_UNUSED(module); }
};

/// Run the per-module IR pipeline on `module`.
///
/// `optionSet` holds the options of the linkage that the module belongs to, and
/// `languageVersion` is the language version of the source code of the module, which
/// decides how some of the checks judge the code. The pipeline reports to `sink`.
///
/// Returns false when the pipeline stopped early, because `module` holds a type that
/// contains itself: the passes that it skipped could fail to end on such a type. The
/// module is then not in the form that linking expects, and `sink` holds an error.
///
bool runModuleIRPipeline(
    IRModule* module,
    CompilerOptionSet& optionSet,
    SlangLanguageVersion languageVersion,
    ModuleIRPipelineFrontEndSteps& frontEndSteps,
    DiagnosticSink* sink);

} // namespace Slang
