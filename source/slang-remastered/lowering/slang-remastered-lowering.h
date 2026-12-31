// slang-remastered-lowering.h
#pragma once

///
/// This file declares lowering: the step that turns a module that the remastered front
/// end has checked, a checked module, into IR. `lowering.md` describes the step, and says which
/// declarations and which constructs it lowers.
///

#include "slang-remastered/front-end/checker/slang-remastered-module.h"

namespace Slang
{
struct IRModule;
}

namespace SlangRemastered
{

/// Lower the module `module` to IR.
///
/// The function adds to `irModule` the instructions of each declaration of the module
/// that it can lower: a struct with its fields, an enum, a function or a constructor
/// with its body, a global variable with its initial value, and a compile-time constant.
/// It reports each declaration, and each construct of a body, that it cannot lower yet
/// to `sink`, as an error. The IR of a module with such an error is incomplete.
///
/// `module` must be a module that `checkModule` checked in `compileScope`, and neither
/// that check nor the check of the core module may have reported an error. `irModule`
/// must not be null.
///
void lowerModule(
    const CompileScope& compileScope,
    const CheckedModule& module,
    Slang::IRModule* irModule,
    DiagnosticSink* sink);

} // namespace SlangRemastered
