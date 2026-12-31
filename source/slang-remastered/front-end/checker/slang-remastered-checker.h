// slang-remastered-checker.h
#pragma once

///
/// This file declares the checking of the declarations of a module: the step that
/// computes the facts of the analyses, such as the type of each variable and of each
/// function. `checker.md` describes the step, and `../hir/hir.md` describes analyses and
/// the facts that they compute. The file also declares the question of whether the
/// checker takes generic arguments for a generic declaration, which a consumer of the
/// facts asks in order to know which declarations the facts can use.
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

/// Does the checker take generic arguments for the generic declaration of `generic`?
///
/// The checker takes them for a declaration whose declared parameters are all type
/// parameters, and whose `where` clauses each state a conformance proposition. For
/// any other generic declaration, it reports as not supported each term of a
/// signature or of a body that gives the declaration generic arguments, so no fact
/// of a module without errors uses such a declaration from outside the declaration
/// itself.
///
/// `generic` must be the binding of a generic declaration.
///
bool doesCheckerTakeGenericArgumentsFor(const DeclBinding* generic);

/// Does the checker judge the requirement of `requirement`, a requirement of an
/// interface?
///
/// The checker judges four kinds of requirement, and no other kind yet:
///
/// - A function without generic parameters
/// - An associated type that states no `where` clause
/// - A conformance requirement that a base of such an associated type states
/// - A conformance requirement that a base of the interface states
///
/// For a requirement that it judges, the checker finds what each conforming struct
/// provides for the requirement, and it lets a term name a requirement that has a
/// name through a witness. It reports a conformance to an interface with any other
/// requirement, and each term that names such a requirement, so no fact of a module
/// without errors uses one.
///
bool doesCheckerJudgeRequirement(const DeclBinding* requirement);

} // namespace SlangRemastered
