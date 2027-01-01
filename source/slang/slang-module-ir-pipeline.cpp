// slang-module-ir-pipeline.cpp
#include "slang-module-ir-pipeline.h"

//
// # The Per-Module IR Pipeline
//
// This file implements `runModuleIRPipeline()`, whose declaration says what the pipeline
// is for. The function is one fixed sequence of passes, and each comment in it says what
// its pass does and why the pass stands where it does.
//

#include "slang-compiler.h"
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
#include "slang/ir/slang-ir.h"

namespace Slang
{

bool runModuleIRPipeline(
    IRModule* module,
    CompilerOptionSet& optionSet,
    SlangLanguageVersion languageVersion,
    ModuleIRPipelineFrontEndSteps& frontEndSteps,
    DiagnosticSink* sink)
{
    // First, lower error handling logic into normal control flow.
    // This includes lowering throwing functions into functions that
    // returns a `Result<T,E>` value, translating `tryCall` into
    // normal `call` + `ifElse`, etc.
    lowerErrorHandling(module, sink);

    // Lower `defer` so that later passes need not be aware of it.
    lowerDefer(module, sink);

    // The front end that lowered the module may have work of its own to do now that every
    // `defer` is lowered, and before the passes below change the code further.
    //
    frontEndSteps.runAfterLoweringOfDefer(module);

    // Synthesize some code we want to make sure is inlined and simplified
    synthesizeBitFieldAccessors(module);

    // Lower `IRExpandType` types to use `IRExpand`, where the pattern type
    // is nested inside the `IRExpand` as its children, instead of being same
    // level entities as the ExpandType itself.
    // This will unify the specialization logic for both type and value level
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

    // Next, attempt to promote local variables to SSA temporaries and do basic
    // simplifications. Diagnose folding that failed due to target-defined
    // behavior. (E.g., oversized shifts, INT_MIN / -1)
    //
    constructSSA(module);
    applySparseConditionalConstantPropagation(module, nullptr, sink);

    bool minimumOptimizations = optionSet.shouldPerformMinimumOptimizations();
    if (!minimumOptimizations)
    {
        simplifyCFG(module, CFGSimplificationOptions::getDefault());
        auto peepholeOptions = PeepholeOptimizationOptions::getPrelinking();
        peepholeOptimize(nullptr, module, peepholeOptions);
    }

    IRDeadCodeEliminationOptions dceOptions = IRDeadCodeEliminationOptions();
    dceOptions.keepExportsAlive = true;
    dceOptions.keepLayoutsAlive = true;
    dceOptions.useFastAnalysis = true;

    for (auto inst : module->getGlobalInsts())
    {
        if (auto func = as<IRGlobalValueWithCode>(inst))
            eliminateDeadCode(func, dceOptions);
    }

    // Where possible, move loop condition checks to the end of loops, and wrap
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
    //   duplicated code the the conditional value. Users don't tend to put
    //   huge gobs of code in the conditional expression in loops however.
    if (optionSet.getBoolOption(CompilerOptionName::LoopInversion))
    {
        invertLoops(module);
    }

    // Next, inline calls to any functions that have been
    // marked for mandatory "early" inlining.
    //
    // Note: We performed certain critical simplifications
    // above, before this step, so that the body of functions
    // subject to mandatory inlining can be simplified ahead
    // of time. By simplifying the body before inlining it,
    // we can make sure that things like superfluous temporaries
    // are eliminated from the callee, and not copied into
    // call sites.
    //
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

    if (optionSet.shouldRunNonEssentialValidation())
    {
        // We don't allow recursive types.
        checkForRecursiveTypes(module, sink);

        if (sink->getErrorCount() != 0)
            return false;

        // Propagate `constexpr`-ness through the dataflow graph (and the
        // call graph) based on constraints imposed by different instructions.
        propagateConstExpr(module, sink);

        // Check for using uninitialized values
        checkForUsingUninitializedValues(module, sink);

        // TODO: give error messages if any `undefined` or
        // instructions remain.

        checkForMissingReturns(module, sink, languageVersion, CodeGenTarget::None, true);

        // Check for invalid differentiable function body.
        checkAutoDiffUsages(module, sink);

        checkForOperatorShiftOverflow(module, sink);

        if (languageVersion >= SlangLanguageVersion::SLANG_LANGUAGE_VERSION_2025)
        {
            // We do not allow specializing a generic function with an existential type.
            addDecorationsForGenericsSpecializedWithExistentials(module, sink);
        }

        // Reading from mesh shader outputs is not allowed.
        checkForMeshOutputReads(module, sink);
    }
    else
    {
        // Missing returns are an unconditional error in Slang 202c, so we'll
        // check them even if non-essential validation has been turned off.
        if (languageVersion >= SlangLanguageVersion::SLANG_LANGUAGE_VERSION_202C)
        {
            checkForMissingReturns(module, sink, languageVersion, CodeGenTarget::None, true);
        }
    }

    // The "mandatory" optimization passes may make use of the
    // `IRHighLevelDeclDecoration` type to relate IR instructions
    // back to AST-level code in order to improve the quality
    // of diagnostics that are emitted.
    //
    // While it is important for these passes to have access
    // to AST-level information, allowing that information to
    // flow into later steps (e.g., code generation) could lead
    // to unclean layering of the parts of the compiler.
    // In principle, back-end steps should not need to know where
    // IR code came from.
    //
    // In order to avoid problems, we run a pass here to strip
    // out any decorations that should not be relied upon by
    // later passes.
    //
    {
        stripFrontEndOnlyInstructions(module);

        stripImportedWitnessTable(module);

        // Stripping out decorations could leave some dead code behind
        // in the module. To clean up after ourselves we also run a
        // dead-code elimination pass here, but make sure to set our
        // options so that we don't eliminate anything that has been
        // marked for export.
        //
        eliminateDeadCode(module, dceOptions);
    }

    return true;
}

} // namespace Slang
