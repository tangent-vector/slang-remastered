// slang-remastered-checker.h
#pragma once

///
/// This file declares the checking of the declarations of a module: the step that
/// computes the facts of the analyses, such as the type of each variable and of each
/// function. `checker.md` describes the step, and `../hir/hir.md` describes analyses and
/// the facts that they compute.
///
/// The file also declares `getInstanceSourceOfCallable`, which tells a later stage of
/// the compiler something that the checker decides about a callable and that no fact
/// of an analysis holds.
///

#include "slang-remastered/front-end/checker/slang-remastered-compile-scope.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// Check the declarations of the module of `moduleBinding`.
///
/// The function computes the fact of each analysis for each declaration of the module
/// that the analysis is about, and stores each result in the analysis tables of
/// `compileScope`. Afterward, the tables hold a complete entry for each such analysis
/// and declaration. The order in which the function computes the facts, and reports
/// what it finds, is not part of its contract.
///
/// The function reports each error that an analysis finds to `sink`. An analysis of a
/// declaration with an error still has a result. In a result that is a value, the
/// error value stands for each part that the error concerns. In a result that is a
/// body node, an `ErrorExpr` or an `ErrorStmt` stands for each such part, and the
/// result has no node at all for a body that the checker cannot check.
///
/// `moduleBinding` must be the binding of a module that `collectDeclarations` returned
/// and that `validateDeclarations` has validated, and the declarations of that module
/// must exist for as long as `compileScope` does. Unless the module is the core module
/// itself, `compileScope` must hold the core module.
///
void checkDeclarations(
    CompileScope& compileScope,
    const DeclBinding* moduleBinding,
    DiagnosticSink* sink);

/// The way in which the body of a callable gets an instance to work on, which `this`
/// denotes in the body.
///
enum class InstanceSource : uint8_t
{
    /// The body works on no instance: the callable is a member of a module, or it
    /// carries the modifier `static`.
    ///
    None,

    /// The callable is called on an instance, which its body can read.
    ///
    Receiver,

    /// The callable is a constructor: its body fills in the instance that the
    /// constructor returns.
    ///
    Result,
};

/// Get the way in which the body of the callable of `binding` gets an instance to work
/// on.
///
/// `binding` must be the binding of a function, of an entry point or of a constructor.
///
InstanceSource getInstanceSourceOfCallable(const DeclBinding* binding);

} // namespace SlangRemastered
