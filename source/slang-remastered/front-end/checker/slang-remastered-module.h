// slang-remastered-module.h
#pragma once

///
/// This file declares the check of a module: the function that takes a module from the
/// text of its source units to checked declarations. `checker.md` describes the steps
/// of the check, and how a module gets the declarations of the core module.
///

#include "slang-remastered/front-end/checker/slang-remastered-compile-scope.h"
#include "slang-remastered/front-end/lexer/slang-remastered-source-unit.h"
#include "slang-remastered/front-end/slang-remastered-imported-diagnostic-names.h"

namespace SlangRemastered
{

/// A module that the front end has checked.
///
struct CheckedModule
{
    /// The binding of the module.
    ///
    const DeclBinding* binding = nullptr;

    /// The syntax of the module, which the compile scope of the check owns.
    ///
    const ModuleSyntax* syntax = nullptr;
};

/// Check the module with the source units `sourceUnits`.
///
/// The function lexes and parses each source unit, collects and validates the
/// declarations of the module, and checks them. The module imports the core module,
/// which the function checks first, in the same compile scope. Afterward the analysis
/// tables of `compileScope` hold each fact about each declaration of the module. The
/// function reports each `import` declaration as not supported, and the module imports
/// nothing but the core module.
///
/// Every step reports to `sink`, and the text of the core module becomes a source file
/// of the source manager of `sink`. The source view of each source unit must be a view
/// of that source manager.
///
/// `sourceUnits` must not be empty. `compileScope` must be a compile scope in which no
/// module has been checked: a compile scope serves the check of one module. It owns
/// everything that the function creates but the source file of the core module, which
/// the source manager owns. The result is valid for as long as `compileScope` and that
/// source manager exist.
///
CheckedModule checkModule(
    CompileScope& compileScope,
    ConstArrayView<SourceUnit> sourceUnits,
    DiagnosticSink* sink);

/// Does the checker take generic arguments for the generic declaration of `generic`?
///
/// The checker takes them for a declaration whose generic parameters are all type
/// parameters, and which states no constraint on them. It reports a use that gives
/// generic arguments to any other generic declaration as not supported, so a module
/// without errors uses such a declaration nowhere outside the declaration itself.
///
/// `generic` must be the binding of a generic declaration.
///
bool doesCheckerTakeGenericArgumentsFor(const DeclBinding* generic);

/// Get the text of the core module: the module of the declarations that every module
/// can use without an import, such as the type `Int`.
///
/// The result has static storage duration.
///
UnownedStringSlice getTextOfCoreModule();

} // namespace SlangRemastered
