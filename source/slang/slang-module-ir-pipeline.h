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

#include "slang.h"
#include "slang/slang-compiler-options.h"

namespace Slang
{

struct IRModule;
class DiagnosticSink;
class TranslationUnitRequest;

/// The steps of the per-module IR pipeline that only the front end that lowered a module
/// can carry out.
///
/// The pipeline calls each step at a fixed place among its passes. A front end that has
/// nothing to do for a step keeps the definition of the step that does nothing.
///
struct ModuleIRPipelineFrontEndSteps
{
    /// Run the work that the front end has for `module` once every `defer` statement is
    /// lowered.
    ///
    /// The pipeline calls this step when it has lowered the `defer` statements of the
    /// module. The code that a scope defers then stands before each `return` that leaves
    /// the scope.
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
/// `module` must hold the whole IR of a module that a front end lowered without an
/// error. It must also hold a copy of each function of another module that a call in it
/// must inline early, which `prelinkIR()` makes.
///
/// Returns false when the pipeline stopped before its last pass, and the module is then
/// not in the form that linking expects. The pipeline stops only when the options ask
/// for the validation that is not essential, and only when `sink` holds an error by the
/// time the pipeline has looked for a type that contains itself: the passes that follow
/// cannot handle such a type. The error can be one that an earlier pass of the pipeline
/// reported, or one that the sink held before the call.
///
bool runModuleIRPipeline(
    IRModule* module,
    CompilerOptionSet& optionSet,
    SlangLanguageVersion languageVersion,
    ModuleIRPipelineFrontEndSteps& frontEndSteps,
    DiagnosticSink* sink);

/// Run the per-module IR pipeline on `module`, the IR that a front end has generated for
/// the module of `translationUnit`, and make the module ready for linking.
///
/// The function takes the options and the language version from the translation unit,
/// and reports to the sink of its compile request. The requirements of
/// `runModuleIRPipeline()` on `module` apply.
///
/// When the pipeline runs to its end, the function then does what a compile request
/// needs of every front end after the pipeline:
///
/// - It validates the IR, when the request asks for the validation of IR.
/// - It dumps the IR under the label `LOWER-TO-IR`, when the request asks for dumps of
///   the IR.
/// - It builds the map from mangled names to the global instructions of the module, by
///   which IR linking finds an instruction.
///
/// Returns false, and does none of those things, when the pipeline stopped early. The
/// sink then holds an error, so the request fails and nothing links the module.
///
bool runModuleIRPipelineForTranslationUnit(
    TranslationUnitRequest* translationUnit,
    IRModule* module,
    ModuleIRPipelineFrontEndSteps& frontEndSteps);

} // namespace Slang
