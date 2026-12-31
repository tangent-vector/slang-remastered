// slang-remastered-compile-scope.h
#pragma once

///
/// This file declares the compile scope: the owner of every object that the compile of
/// one module creates. `checker.md` describes it.
///

#include "slang-remastered/front-end/hir/slang-remastered-analyses.h"
#include "slang-remastered/front-end/parser/slang-remastered-parser.h"

namespace SlangRemastered
{

/// The syntax of one module: the token list and the syntax tree of each of its source
/// units.
///
struct ModuleSyntax
{
    /// The token list of each source unit, in the order of the source units.
    ///
    List<TokenList> tokenLists;

    /// What the parser made of each source unit, in the same order. The tree of each
    /// refers to its token list in `tokenLists`.
    ///
    List<ParsedSourceUnit> parsedSourceUnits;

    /// The syntax tree of each source unit, in the same order. Each entry points into
    /// `parsedSourceUnits`, which must not change once this list is filled.
    ///
    List<const SyntaxTree*> trees;
};

/// The compile scope of one module: the owner of every object that the compile of the
/// module creates.
///
/// The syntax, the declarations, the values and the facts of the compile refer to each
/// other by address, and all of them are valid for as long as the compile scope exists.
/// A compile scope holds the module that it compiles and each module that the module
/// imports, the core module among them.
///
struct CompileScope
{
    CompileScope();
    CompileScope(const CompileScope&) = delete;
    CompileScope& operator=(const CompileScope&) = delete;
    ~CompileScope();

    /// The arena from which the compile allocates its syntax nodes, its declarations,
    /// its values and its body nodes.
    ///
    MemoryArena arena;

    /// The pool that holds the lexemes of the compile.
    ///
    TokenPool tokenPool;

    /// The table that holds the values of the compile.
    ///
    ValueTable values;

    /// The tables that hold the facts of the compile.
    ///
    AnalysisTables analyses;

    /// The binding of the core module, or null before the compile has checked the core
    /// module.
    ///
    const DeclBinding* coreModule = nullptr;

    /// Create the record of the syntax of one more module, which the compile scope owns.
    ///
    ModuleSyntax* addModuleSyntax();

private:
    /// The record of the syntax of each module, which the compile scope owns and frees.
    ///
    List<ModuleSyntax*> m_moduleSyntaxes;
};

} // namespace SlangRemastered
