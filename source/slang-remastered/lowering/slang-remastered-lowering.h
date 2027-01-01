// slang-remastered-lowering.h
#pragma once

///
/// This file declares lowering: the step that turns a module that the remastered front
/// end has checked, a checked module, into IR. `lowering.md` describes the step, and says which
/// declarations and which constructs it lowers.
///

#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
#include "slang/slang-profile.h"

namespace Slang
{
struct IRModule;
}

namespace SlangRemastered
{

/// How a program refers to an entry point of a module.
///
/// A program finds the IR function of an entry point by a name that the module exports,
/// and the back end reads the stage of the entry point from a decoration of that
/// function. Lowering gives the IR function of an entry point both, for each entry point
/// that has such a record.
///
struct EntryPointLinkage
{
    /// The binding of the entry point, whose leaf content is an entry point.
    ///
    const DeclBinding* binding = nullptr;

    /// The name under which the module exports the IR function of the entry point. It
    /// is not empty.
    ///
    String exportedName;

    /// The profile that the entry point is compiled for, which gives its stage.
    ///
    Slang::Profile profile;

    /// The name that the entry point has in the code that the back end generates.
    ///
    String name;

    /// The name of the module, as the back end reports it for the entry point.
    ///
    String moduleName;

    /// The stage attributes of the entry point, of which lowering uses the size of a
    /// thread group.
    ///
    StageAttributes stageAttributes;
};

/// Lower the module `module` to IR.
///
/// The function adds to `irModule` the instructions of each declaration of the module
/// that it can lower: a struct with its fields, an enum, a function or a constructor
/// with its body, a global variable with its initial value, and a compile-time constant.
/// It reports each declaration, and each construct of a body, that it cannot lower yet
/// to `sink`, as an error. The IR of a module with such an error is incomplete.
///
/// The function exports the IR function of each entry point that `entryPointLinkages`
/// has a record for, under the name of the record, and decorates it as the entry point
/// of the stage of the record. An entry point without a record is lowered as a function
/// that the module does not export.
///
/// `module` must be a module that `checkModule` checked in `compileScope`, and neither
/// that check nor the check of the core module may have reported an error. `irModule`
/// must not be null. Each record of `entryPointLinkages` must name an entry point of
/// `module` that has no generic parameter in scope, and no two records may name the
/// same one.
///
void lowerModule(
    const CompileScope& compileScope,
    const CheckedModule& module,
    ConstArrayView<EntryPointLinkage> entryPointLinkages,
    Slang::IRModule* irModule,
    DiagnosticSink* sink);

} // namespace SlangRemastered
