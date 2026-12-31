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
/// which the function checks first, in the same compile scope, when the compile scope
/// does not hold it yet. Afterward the analysis tables of `compileScope` hold each fact
/// about each declaration of the module.
///
/// Every step reports to `sink`, and the text of the core module becomes a source file
/// of the source manager of `sink`. The source view of each source unit must be a view
/// of that source manager.
///
/// `sourceUnits` must not be empty. `compileScope` owns everything that the function
/// creates, and the result is valid for as long as `compileScope` exists.
///
CheckedModule checkModule(
    CompileScope& compileScope,
    ConstArrayView<SourceUnit> sourceUnits,
    DiagnosticSink* sink);

/// Get the text of the core module: the module of the declarations that every module
/// can use without an import, such as the type `Int`.
///
/// The result has static storage duration.
///
UnownedStringSlice getTextOfCoreModule();

} // namespace SlangRemastered
