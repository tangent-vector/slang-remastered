// slang-remastered-validation.h
#pragma once

///
/// This file declares the validation of the declarations of a module: the step of
/// checking that reports each declaration that breaks a rule of placement, of
/// modifiers, or of the form of a declaration, and each name that a scope declares
/// twice. `checker.md` describes the step.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// Report each declaration of a module that breaks a rule of placement, of modifiers,
/// or of the form of a declaration.
///
/// The function reports the following to `sink`:
///
/// - A declaration in a scope in which a declaration of its content class may not stand
/// - A modifier of a class that the declaration may not carry where it stands
/// - A modifier that an earlier modifier of the same declaration excludes
/// - A declaration that lacks a modifier that it must carry where it stands
/// - A declaration whose name an earlier declaration of its scope has taken, unless
///   every declaration of the scope with that name is overloadable
/// - A variable declaration whose keyword and rate modifier state no category
/// - A rate modifier, on a parameter of an entry point, whose rate is not one that such
///   a parameter can have
/// - A part of a declaration that a declaration of its kind cannot have: the result type
///   of an entry point or of a constructor, an effect clause or an operator for a name
///   on an entry point, a fixity modifier on a function that is not an operator function
///   with one parameter, and the external label of a parameter
/// - A declaration that lacks a part that it needs: the fixity modifier of an operator
///   function with one parameter, the result type of a subscript, the type of a field,
///   and the bases clause of an extension
///
/// It judges the modifiers of the declarations of the head of a source unit as well,
/// and it judges no attribute.
///
/// The function reports one thing about two kinds of declaration, and judges nothing
/// else of them: a variable declaration without a category, and a declaration that
/// stands where no declaration of its content class may stand. Only a rule for the
/// class and the place of a declaration says which modifiers and parts it may have.
///
/// `trees` must be the syntax trees of the source units of the module, and
/// `moduleBinding` must be the binding that `collectDeclarations` returned for them.
///
void validateDeclarations(
    ConstArrayView<const SyntaxTree*> trees,
    const DeclBinding* moduleBinding,
    DiagnosticSink* sink);

} // namespace SlangRemastered
