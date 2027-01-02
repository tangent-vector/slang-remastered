// slang-remastered-lowering.h
#pragma once

///
/// This file declares lowering: the step that turns a module that the remastered front
/// end has checked, a checked module, into IR. `lowering.md` describes the step, and says which
/// declarations and which constructs it lowers.
///

#include "slang-remastered/front-end/checker/slang-remastered-module.h"
#include "slang-remastered/front-end/checker/slang-remastered-stage-attributes.h"
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"
#include "slang/slang-profile.h"
#include "slang/slang-type-system-shared.h"

namespace Slang
{
struct IRModule;
}

namespace SlangRemastered
{

/// What the decorations of the IR function of an entry point state.
///
/// The steps that build a program from the IR of its modules read three decorations of
/// the IR function of an entry point. IR linking finds the function by the name of its
/// export decoration. The back end reads the stage and the names of the entry point
/// from its entry-point decoration, and the size of a thread group from a decoration of
/// its own. Lowering gives the IR function of an entry point those decorations when its
/// caller passes such a record for the entry point.
///
struct EntryPointDecorations
{
    /// The binding of the entry point, whose leaf content is an entry point.
    ///
    const DeclBinding* binding = nullptr;

    /// The name that the export decoration states, under which the module exports the
    /// IR function of the entry point. It is not empty.
    ///
    String exportedName;

    /// The profile that the entry-point decoration states, whose stage is the stage
    /// that the entry point is compiled for.
    ///
    Slang::Profile profile;

    /// The name of the entry point that the entry-point decoration states. A back end
    /// gives the entry point this name in the code that it generates, unless the target
    /// or an option of the compilation decides the name.
    ///
    String name;

    /// The name of the module that the entry-point decoration states, which a back end
    /// reports as the module of the entry point.
    ///
    String moduleName;

    /// Whether the IR function gets a decoration for the size of a thread group.
    ///
    bool hasThreadGroupSize = false;

    /// The number of threads of a thread group along each of its axes, which that
    /// decoration states, when `hasThreadGroupSize` is true.
    ///
    int32_t threadGroupSize[kThreadGroupAxisCount] = {0, 0, 0};
};

/// The name under which a module exports the IR instruction of a program parameter or
/// of a field of a struct: the IR global parameter of the program parameter, or the IR
/// key of the field.
///
/// Lowering gives the instruction an export decoration when its caller passes such a
/// record for the declaration. A caller passes one for a declaration that another IR
/// module refers to by that name, as the IR module that holds the layout of a program
/// refers to the parameters and the fields that the layout names. IR linking joins the
/// two instructions of one name.
///
struct ExportOfDeclaration
{
    /// The binding of the declaration: a program parameter of module scope, or a field
    /// of a struct.
    ///
    const DeclBinding* binding = nullptr;

    /// The name that the export decoration states. It is not empty.
    ///
    String exportedName;
};

/// Lower the module `module` to IR.
///
/// The function adds to `irModule` the instructions of each declaration of the module
/// that it can lower: a struct with its fields, an enum, an interface, a function or a
/// constructor with its body, a variable with a storage rate with its initial value, a
/// program parameter, and a compile-time constant. It reports each declaration, and
/// each construct of a body, that it cannot lower yet to `sink`, as an error. The IR of
/// a module with such an error is incomplete.
///
/// For each record of `decorationsOfEntryPoints`, the function gives the IR function of
/// the entry point of the record's `binding` the decorations that the record describes:
/// an export decoration with the record's `exportedName`, an entry-point decoration with
/// its `profile`, `name` and `moduleName`, and, when its `hasThreadGroupSize` is true, a
/// decoration with its `threadGroupSize`. An entry point without a record is lowered as
/// a function that the module does not export.
///
/// For each record of `exportsOfDeclarations`, the function gives the IR instruction of
/// the declaration of the record's `binding` an export decoration with the record's
/// `exportedName`. A program parameter or a field without a record is lowered as an
/// instruction that the module does not export.
///
/// The function also exports the key of each requirement of an interface, under a name
/// that it makes from the name of `irModule` and from the names of the declarations
/// that hold the requirement. IR linking finds the entries of a witness table by those
/// names, so the IR modules that a program links together must have different names.
///
/// `module` must be a module that `checkModule` checked in `compileScope`, and neither
/// that check nor the check of the core module may have reported an error. `irModule`
/// must not be null. The `binding` of each record of `decorationsOfEntryPoints` must be
/// the binding of an entry point of module scope of `module` that has no generic
/// parameter, and no two records may have the same `binding`. The `binding` of each
/// record of `exportsOfDeclarations` must be the binding of a program parameter of
/// module scope of `module`, or of a field of a struct of `module`, and no two records
/// may have the same `binding`.
///
void lowerModule(
    const CompileScope& compileScope,
    const CheckedModule& module,
    ConstArrayView<EntryPointDecorations> decorationsOfEntryPoints,
    ConstArrayView<ExportOfDeclaration> exportsOfDeclarations,
    Slang::IRModule* irModule,
    DiagnosticSink* sink);

/// Get the base type of the inherited compiler that `coreType`, a scalar core type,
/// stands for.
///
/// `Int` and `Int32` stand for one base type, the signed integers of 32 bits, and
/// `UInt` and `UInt32` stand for the unsigned integers of 32 bits: the only integer
/// types of the inherited compiler whose width a target chooses are those of the width
/// of a pointer.
///
Slang::BaseType getBaseTypeOfScalarCoreType(CoreType coreType);

} // namespace SlangRemastered
