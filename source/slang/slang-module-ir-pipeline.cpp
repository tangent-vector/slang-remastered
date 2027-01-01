// slang-module-ir-pipeline.cpp
#include "slang/slang-module-ir-pipeline.h"

//
// # The Per-Module IR Pipeline
//
// This file implements `runModuleIRPipeline()`, whose declaration says what the pipeline
// is for.
//
// The passes of the pipeline are the "mandatory" optimizations: they run at every level
// of optimization that a compilation can ask for. They serve two purposes:
//
// - They simplify the code of a module once. The back end compiles the code of a module
//   again for each entry point and each target that uses the module, and a module can be
//   serialized and loaded again, so every later use of the module shares the benefit.
// - They establish what the validation of the pipeline needs. Some rules of the language
//   can be judged only with dataflow information, such as the rule that a variable has a
//   value before it is used, and the simplified code in SSA form gives that information.
//
// The pipeline has five phases, which `runModuleIRPipeline()` runs in this order:
//
// - `lowerConstructsOfFrontEnd()` replaces the constructs that only the pipeline
//   understands, such as error handling and `defer`, with ordinary code. It also runs
//   what has to see the code as lowering emitted it, with local variables that are not
//   yet values of SSA form.
// - `simplifyFunctions()` constructs SSA form and simplifies each function by itself.
// - `inlineCallsThatMustBeInlinedEarly()` follows the simplification, so that the body
//   of a callee is simple before it is copied to each call.
// - `validateModule()` reports the mistakes that only an analysis of the IR finds. It
//   follows the other phases, because it judges the simplified code with every
//   mandatory call inlined.
// - `stripInstructionsOfFrontEnd()` removes what only the phases before it needed.
//

#include "slang/ir-passes/slang-ir-autodiff.h"
#include "slang/ir-passes/slang-ir-bit-field-accessors.h"
#include "slang/ir-passes/slang-ir-check-class-reference-initialization.h"
#include "slang/ir-passes/slang-ir-check-differentiability.h"
#include "slang/ir-passes/slang-ir-check-recursion.h"
#include "slang/ir-passes/slang-ir-check-specialize-generic-with-existential.h"
#include "slang/ir-passes/slang-ir-constexpr.h"
#include "slang/ir-passes/slang-ir-dce.h"
#include "slang/ir-passes/slang-ir-inline.h"
#include "slang/ir-passes/slang-ir-loop-inversion.h"
#include "slang/ir-passes/slang-ir-lower-defer.h"
#include "slang/ir-passes/slang-ir-lower-error-handling.h"
#include "slang/ir-passes/slang-ir-lower-expand-type.h"
#include "slang/ir-passes/slang-ir-mesh-output-reads.h"
#include "slang/ir-passes/slang-ir-missing-return.h"
#include "slang/ir-passes/slang-ir-operator-shift-overflow.h"
#include "slang/ir-passes/slang-ir-peephole.h"
#include "slang/ir-passes/slang-ir-sccp.h"
#include "slang/ir-passes/slang-ir-simplify-cfg.h"
#include "slang/ir-passes/slang-ir-ssa.h"
#include "slang/ir-passes/slang-ir-strip.h"
#include "slang/ir-passes/slang-ir-use-uninitialized-values.h"
#include "slang/ir/slang-ir-insts.h"
#include "slang/ir/slang-ir-util.h"
#include "slang/ir/slang-ir-validate.h"
#include "slang/ir/slang-ir.h"
#include "slang/slang-compiler.h"

namespace Slang
{

/// Get the options with which the pipeline eliminates dead code.
///
/// The pipeline keeps the instructions that a module exports, and the layouts that it
/// holds, whether or not anything in the module uses them, because linking reaches them
/// from outside the module.
///
static IRDeadCodeEliminationOptions getDeadCodeEliminationOptions()
{
    IRDeadCodeEliminationOptions options;
    options.keepExportsAlive = true;
    options.keepLayoutsAlive = true;
    options.useFastAnalysis = true;
    return options;
}

/// Replace the constructs in `module` that only the pipeline understands with ordinary
/// code, and run the checks and the steps of the front end that need the code as
/// lowering emitted it.
///
static void lowerConstructsOfFrontEnd(
    IRModule* module,
    ModuleIRPipelineFrontEndSteps& frontEndSteps,
    DiagnosticSink* sink)
{
    // We first lower error handling logic into normal control flow.
    // This includes lowering throwing functions into functions that
    // returns a `Result<T,E>` value, translating `tryCall` into
    // normal `call` + `ifElse`, etc.
    lowerErrorHandling(module, sink);

    // We lower `defer` so that later passes need not be aware of it. The pass copies
    // the deferred code of a scope before every exit of the scope, so it runs once the
    // lowering of error handling has made ordinary control flow of the exits that a
    // `throw` or a failed call takes.
    lowerDefer(module, sink);

    // The front end that lowered the module may have work of its own to do now that every
    // `defer` is lowered, and before the passes below change the code further.
    //
    frontEndSteps.runAfterLoweringOfDefer(module);

    // We synthesize the accessors of bit fields here, so that the phases below inline
    // and simplify their code together with the code that lowering emitted.
    synthesizeBitFieldAccessors(module);

    // We lower `IRExpandType` types to use `IRExpand`, where the pattern type
    // is nested inside the `IRExpand` as its children, instead of being same
    // level entities as the ExpandType itself.
    // This unifies the specialization logic for both type and value level
    // expansion.
    lowerExpandType(module);

    // Only the front end that lowered the module knows which variables of the source code
    // the local variables of the IR stand for, so it inserts the stores that a debugger
    // reads their values from. Those stores are made while the variables still exist,
    // before the construction of SSA form replaces them with values.
    //
    frontEndSteps.insertDebugValueStores(module);

    // A class reference is never null. That is a rule of the language rather than a lint, so we
    // check that constructors and `out` parameters assign class references even when
    // non-essential validation is disabled. The check reads the storage of a struct constructor
    // as lowering emits it, a `var` with stores to its fields, so it runs before SSA construction
    // promotes that `var` to values.
    checkClassReferenceInitialization(module, sink);
}

/// Construct SSA form for `module`, and simplify each of its functions by itself.
///
static void simplifyFunctions(IRModule* module, CompilerOptionSet& optionSet, DiagnosticSink* sink)
{
    // We promote local variables to SSA temporaries and do basic
    // simplifications. The constant propagation diagnoses folding that failed
    // due to target-defined behavior. (E.g., oversized shifts, INT_MIN / -1)
    //
    constructSSA(module);
    applySparseConditionalConstantPropagation(module, nullptr, sink);

    // The simplification of the control-flow graph and the peephole optimizations are
    // the part of this phase that a compilation with minimum optimizations leaves out.
    //
    if (!optionSet.shouldPerformMinimumOptimizations())
    {
        simplifyCFG(module, CFGSimplificationOptions::getDefault());
        auto peepholeOptions = PeepholeOptimizationOptions::getPrelinking();
        peepholeOptimize(nullptr, module, peepholeOptions);
    }

    // The simplifications above leave instructions without a use behind, which we
    // remove from each function.
    //
    const IRDeadCodeEliminationOptions dceOptions = getDeadCodeEliminationOptions();
    for (auto inst : module->getGlobalInsts())
    {
        if (auto func = as<IRGlobalValueWithCode>(inst))
            eliminateDeadCode(func, dceOptions);
    }

    // Where possible, we move loop condition checks to the end of loops, and wrap
    // the loop in an 'if(condition)'.
    // This makes it so that if sccp can see that the loop will always loop
    // at least once it can record this information by removing the outer
    // conditional.
    // This has advantages:
    // - Uninitialized variable usage detection doesn't have to
    //   worry about a loop never being executed.
    // - The loop condition is evaluated one fewer times.
    // - Allegedly better performance on pipelined processors:
    //   https://en.wikipedia.org/wiki/Loop_inversion
    //
    // And disadvantages
    // - If sccp is unable to eliminate the outer 'if' then we end up with
    //   the code of the condition duplicated. Users don't tend to put
    //   huge gobs of code in the conditional expression in loops however.
    if (optionSet.getBoolOption(CompilerOptionName::LoopInversion))
    {
        invertLoops(module);
    }
}

/// Inline each call in `module` to a function that is marked for mandatory "early"
/// inlining, and simplify the functions that the inlining changed.
///
static void inlineCallsThatMustBeInlinedEarly(
    IRModule* module,
    CompilerOptionSet& optionSet,
    DiagnosticSink* sink)
{
    // Note: We performed certain critical simplifications
    // before this phase, so that the body of functions
    // subject to mandatory inlining can be simplified ahead
    // of time. By simplifying the body before inlining it,
    // we can make sure that things like superfluous temporaries
    // are eliminated from the callee, and not copied into
    // call sites.
    //
    // We repeat the inlining, and the simplification of each function that it changed,
    // until a round changes nothing.
    //
    const bool minimumOptimizations = optionSet.shouldPerformMinimumOptimizations();
    const IRDeadCodeEliminationOptions dceOptions = getDeadCodeEliminationOptions();
    InstHashSet modifiedFuncs(module);
    for (;;)
    {
        bool changed = false;
        modifiedFuncs.clear();
        changed = performMandatoryEarlyInlining(module, &modifiedFuncs.getHashSet());
        if (changed)
        {
            changed = peepholeOptimizeGlobalScope(nullptr, module);
            if (!minimumOptimizations)
            {
                for (auto func : modifiedFuncs.getHashSet())
                {
                    auto codeInst = as<IRGlobalValueWithCode>(func);
                    changed |= constructSSA(func);
                    changed |= applySparseConditionalConstantPropagation(func, nullptr, sink);
                    changed |= peepholeOptimize(nullptr, func);
                    changed |= simplifyCFG(codeInst, CFGSimplificationOptions::getFast());
                    eliminateDeadCode(func, dceOptions);
                }
            }
        }
        if (!changed)
            break;
    }
}

/// Report the mistakes in the source code of `module` that only an analysis of the IR
/// finds.
///
/// Returns false when the validation stopped before its last check, as the contract of
/// `runModuleIRPipeline()` describes.
///
static bool validateModule(
    IRModule* module,
    CompilerOptionSet& optionSet,
    SlangLanguageVersion languageVersion,
    DiagnosticSink* sink)
{
    if (!optionSet.shouldRunNonEssentialValidation())
    {
        // Missing returns are an unconditional error in Slang 202c, so we
        // check them even if non-essential validation has been turned off.
        if (languageVersion >= SlangLanguageVersion::SLANG_LANGUAGE_VERSION_202C)
        {
            checkForMissingReturns(module, sink, languageVersion, CodeGenTarget::None, true);
        }
        return true;
    }

    // We don't allow recursive types. The checks below cannot handle a type that
    // contains itself, so we stop here when the module has one. The test is of every
    // error that the sink holds, so an error of an earlier pass stops the validation as
    // well.
    checkForRecursiveTypes(module, sink);
    if (sink->getErrorCount() != 0)
        return false;

    // We propagate `constexpr`-ness through the dataflow graph (and the
    // call graph) based on constraints imposed by different instructions.
    propagateConstExpr(module, sink);

    // We report each use of a value that may be uninitialized.
    checkForUsingUninitializedValues(module, sink);

    // TODO: give error messages if any `undefined` or
    // instructions remain.

    checkForMissingReturns(module, sink, languageVersion, CodeGenTarget::None, true);

    // A differentiable function has rules for what its body can hold.
    checkAutoDiffUsages(module, sink);

    checkForOperatorShiftOverflow(module, sink);

    if (languageVersion >= SlangLanguageVersion::SLANG_LANGUAGE_VERSION_2025)
    {
        // We do not allow specializing a generic function with an existential type.
        addDecorationsForGenericsSpecializedWithExistentials(module, sink);
    }

    // Reading from mesh shader outputs is not allowed.
    checkForMeshOutputReads(module, sink);
    return true;
}

/// Remove from `module` the instructions that only the earlier phases of the pipeline
/// needed.
///
static void stripInstructionsOfFrontEnd(IRModule* module)
{
    // The "mandatory" optimization passes may make use of the
    // `IRHighLevelDeclDecoration` type to relate IR instructions
    // back to the declarations of the front end that lowered the
    // module, in order to improve the quality of diagnostics that
    // are emitted. A front end whose declarations are not those of
    // the compiler's AST emits no such decoration.
    //
    // While it is important for these passes to have access
    // to that information, allowing it to
    // flow into later steps (e.g., code generation) could lead
    // to unclean layering of the parts of the compiler.
    // In principle, back-end steps should not need to know where
    // IR code came from.
    //
    // In order to avoid problems, we run a pass here to strip
    // out any decorations that should not be relied upon by
    // later passes.
    //
    stripFrontEndOnlyInstructions(module);

    stripImportedWitnessTable(module);

    // Stripping out decorations could leave some dead code behind
    // in the module. To clean up after ourselves we also run a
    // dead-code elimination pass here, with the options that keep
    // anything that has been marked for export.
    //
    eliminateDeadCode(module, getDeadCodeEliminationOptions());
}

bool runModuleIRPipeline(
    IRModule* module,
    CompilerOptionSet& optionSet,
    SlangLanguageVersion languageVersion,
    ModuleIRPipelineFrontEndSteps& frontEndSteps,
    DiagnosticSink* sink)
{
    lowerConstructsOfFrontEnd(module, frontEndSteps, sink);
    simplifyFunctions(module, optionSet, sink);
    inlineCallsThatMustBeInlinedEarly(module, optionSet, sink);

    // The validation stops early for a module that the last phase could not handle
    // either, as the contract of this function describes.
    //
    if (!validateModule(module, optionSet, languageVersion, sink))
        return false;

    stripInstructionsOfFrontEnd(module);
    return true;
}

bool runModuleIRPipelineForTranslationUnit(
    TranslationUnitRequest* translationUnit,
    IRModule* module,
    ModuleIRPipelineFrontEndSteps& frontEndSteps)
{
    auto compileRequest = translationUnit->compileRequest;
    auto sink = compileRequest->getSink();

    const bool didPipelineFinish = runModuleIRPipeline(
        module,
        compileRequest->getLinkage()->m_optionSet,
        translationUnit->getModuleDecl()->languageVersion,
        frontEndSteps,
        sink);
    if (!didPipelineFinish)
        return false;

    validateIRModuleIfEnabled(compileRequest, module);

    if (compileRequest->optionSet.shouldDumpIR())
    {
        DiagnosticSinkWriter writer(sink);
        dumpIR(
            module,
            compileRequest->m_irDumpOptions,
            "LOWER-TO-IR",
            compileRequest->getSourceManager(),
            &writer);
    }

    module->buildMangledNameToGlobalInstMap();
    return true;
}

} // namespace Slang
