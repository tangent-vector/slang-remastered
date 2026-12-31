// slang-remastered-decl-verifier.h
#pragma once

///
/// This file declares the verifier of the declarations of a module, which checks the
/// properties that the scopes, bindings and contents of every module have, whatever
/// source text they came from, and describes the first of them that a module lacks.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"

namespace SlangRemastered
{

/// Check that the declarations beneath `moduleBinding`, the binding of a module, have
/// the properties that the declarations of every module have. `hir.md` describes them.
///
/// The function checks the following:
///
/// - **Bindings.** The binding of the module has no scope, and its content has the class
///   `Module`. Each binding has a content, a syntax tree and a syntax node, and has a
///   name token exactly when its name is not empty.
/// - **Contents.** The class of each content is concrete. A content names the binding
///   that it belongs to. A generic content wraps a content of another class, which
///   names the same binding, and a content of any other class wraps nothing. A content
///   holds a parameter scope and a member scope exactly when the schema gives its class
///   one.
/// - **Scopes.** The owner of a scope is the content that holds it, and each binding of
///   a scope names that scope. Only the member scope of the module has no parent, and
///   only that scope imports a scope. The list by name of a scope holds as many
///   bindings as the scope has named bindings, each of them a named binding of the
///   scope, in the order of their names.
/// - **Parameter scopes.** The parameter scope of an interface holds two bindings: one
///   of the class `ConformingTypeParam`, and then one of the class `WitnessParam`. In
///   the parameter scope of a generic content, no declared parameter stands after a
///   witness parameter. The witness parameters of the constraints that the type
///   parameters state after their names come first, and the node of each is the type
///   ascription clause of exactly one type parameter of the scope. After them stands
///   one witness parameter for each `where` clause of the declaration that states a
///   conformance proposition, in the order of those clauses, with the clause as its
///   node.
/// - **Conformance requirements.** Each conformance requirement of an interface
///   stands at a position that says which declaration states it: before every binding
///   of another class in the member scope, as the requirements of the bases of the
///   interface do, or right after an associated type or after another conformance
///   requirement that follows an associated type, as the requirements of the bases of
///   that associated type do.
///
/// Returns `true` when the declarations have every property. Otherwise the function
/// appends a description of the first property that it found broken to `outProblem`,
/// and returns `false`.
///
/// `moduleBinding` must not be null.
///
bool verifyDeclarations(const DeclBinding* moduleBinding, StringBuilder& outProblem);

} // namespace SlangRemastered
