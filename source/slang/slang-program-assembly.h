// slang-program-assembly.h
#pragma once

///
/// *Program assembly* turns the modules that a front end has checked into the component
/// types of a program.
///
/// This file declares the free functions of program assembly. The common objects define
/// them, in `slang-program-assembly.cpp`, so every library provides them, whichever front
/// end it holds. The member functions of program assembly, such as
/// `Module::_collectShaderParams()` and `FrontEndCompileRequest::checkEntryPoints()`, are
/// declared with their classes.
///
/// The functions fall into four groups:
///
/// - Predicates on a declaration of the AST
/// - The collection of specialization parameters
/// - The creation of the component types of a compile request
/// - The resolution of the stage of an entry point
///

#include "slang/slang-compiler.h"

namespace Slang
{

//
// Predicates on a Declaration
//

/// Is `decl` declared at the scope of a module, of a namespace, or of a file?
///
/// A declaration that a generic declaration wraps is at the scope of that generic
/// declaration. Returns `false` when `decl` is null.
///
bool isGlobalDecl(Decl* decl);

/// Is `decl` a global shader parameter?
///
bool isGlobalShaderParameter(VarDeclBase* decl);

//
// Specialization Parameters
//

/// Collect the existential specialization parameters of a type.
///
/// Adds to `ioSpecializationParams` one specialization parameter for each place of an
/// interface type that a walk of `type` reaches, in the order in which the walk reaches
/// them. The walk goes from an array type or a parameter group type to its element type,
/// and from a struct type to the types of its instance fields. An array type therefore
/// adds as many parameters as its element type does, whatever its element count is.
///
/// Returns `false` when `type` nests more deeply than `kMaxTypeNestingDepth`. The function
/// then reports an error to `sink`, unless `sink` is null. The location of the error is
/// that of the field whose type the walk was in, or `loc` when the walk was in no field.
/// The parameters that the function added before the failure remain in
/// `ioSpecializationParams`.
///
bool collectExistentialSpecializationParamsOfType(
    ASTBuilder* astBuilder,
    SpecializationParams& ioSpecializationParams,
    Type* type,
    SourceLoc loc,
    DiagnosticSink* sink);

//
// Component Types of a Compile Request
//

/// Create a new component type based on `inComponentType`, but with all its requirements
/// filled.
///
RefPtr<ComponentType> fillRequirements(ComponentType* inComponentType);

/// Create a component type to represent the "global scope" of a compile request.
///
/// The component type includes the modules of the compile request and their global
/// parameters, and nothing that is specific to an entry point. It takes no account of the
/// specialization arguments of the compile request.
///
RefPtr<ComponentType> createUnspecializedGlobalComponentType(
    FrontEndCompileRequest* compileRequest);

/// Create a component type to represent the "global scope" of a compile request, along
/// with its entry points.
///
/// The component type includes the component type of the global scope first, and then each
/// entry point of each translation unit of the compile request. The function adds those
/// entry points to `outUnspecializedEntryPoints` in the same order. The component type
/// takes no account of the specialization arguments of the compile request.
///
RefPtr<ComponentType> createUnspecializedGlobalAndEntryPointsComponentType(
    FrontEndCompileRequest* compileRequest,
    List<RefPtr<ComponentType>>& outUnspecializedEntryPoints);

//
// Stage of an Entry Point
//

/// Reconcile the profile of an entry point with the stage that an attribute of the entry
/// point function gives.
///
/// Returns `false`, and changes nothing, when `entryPointFuncDecl` has no
/// `EntryPointAttribute`. Otherwise the function does three things, and returns `true`:
///
/// - It gives `entryPointProfile` the stage of the attribute when the profile has no stage.
/// - It adds the capabilities of the attribute to `entryPointProfile`.
/// - It reports a diagnostic to `sink` when the stage of `entryPointProfile`, or the stage
///   of the profile of a target in `targets`, is known and differs from the stage of the
///   attribute. The function reports no diagnostic about `entryPointProfile` when
///   `optionSet` has the `IgnoreCapabilities` option, and none about a target whose own
///   options have it.
///
bool resolveStageOfProfileWithEntryPoint(
    Profile& entryPointProfile,
    CompilerOptionSet& optionSet,
    const List<RefPtr<TargetRequest>>& targets,
    FuncDecl* entryPointFuncDecl,
    DiagnosticSink* sink);

} // namespace Slang
