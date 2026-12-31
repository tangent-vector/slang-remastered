// slang-remastered-module.cpp
#include "slang-remastered/front-end/checker/slang-remastered-module.h"

#include "slang-remastered/front-end/checker/slang-remastered-checker.h"
#include "slang-remastered/front-end/checker/slang-remastered-collection.h"
#include "slang-remastered/front-end/checker/slang-remastered-validation.h"
#include "slang-remastered/front-end/lexer/slang-remastered-lexer.h"
#include "slang-remastered/front-end/slang-remastered-diagnostics.h"

//
// # Checking a Module
//
// This file runs the steps of the front end on one module, in their order: the lexer
// and the parser on each source unit, and then the collection, the validation and the
// checking of the declarations of the module.
//
// A module can use the declarations of the core module without an import. We give a
// module those declarations by checking the core module from its text, with the same
// steps and in the same compile scope, before the first module that needs it, and by
// making the module import the result. The core module itself imports nothing.
//

namespace SlangRemastered
{

namespace
{

/// Is `declaration` a declaration of the head of a source unit: a `module`, an
/// `implementing`, an `include` or an `import` declaration?
///
bool isHeadDeclaration(const CSTDeclaration* declaration)
{
    switch (declaration->nodeClass)
    {
    case CSTNodeClass::ModuleDeclaration:
    case CSTNodeClass::ImplementingDeclaration:
    case CSTNodeClass::IncludeDeclaration:
    case CSTNodeClass::ImportDeclaration:
        return true;
    default:
        return false;
    }
}

/// Report each `import` declaration in the head of `tree`, because the front end cannot
/// find the module that such a declaration names yet.
///
void reportImportDeclarations(const SyntaxTree& tree, DiagnosticSink* sink)
{
    const auto& declarations = tree.root->declarations;
    for (Index i = 0; i < declarations.getCount(); i++)
    {
        // The head of a source unit ends before its first declaration of another kind.
        // The parser reports an `import` declaration that stands after the head, and
        // one mistake gets one diagnostic.
        //
        const CSTDeclaration* declaration = declarations[i];
        if (!isHeadDeclaration(declaration))
            return;
        if (!is<CSTImportDeclaration>(declaration))
            continue;
        sink->diagnose(Diagnostics::NotSupportedYet{
            .construct = "an import of a module",
            .location = getRangeOfToken(tree, declaration->firstToken)});
    }
}

/// Check the module with the source units `sourceUnits`, which imports the modules
/// whose bindings `importedModules` holds, and nothing else.
///
CheckedModule checkModuleWithImports(
    CompileScope& compileScope,
    ConstArrayView<SourceUnit> sourceUnits,
    ConstArrayView<const DeclBinding*> importedModules,
    DiagnosticSink* sink)
{
    SLANG_ASSERT(sourceUnits.getCount() > 0);
    ModuleSyntax* syntax = compileScope.addModuleSyntax();

    // The trees refer to the token lists by their addresses, so we take the addresses
    // once the list of them has every token list.
    //
    for (const SourceUnit& sourceUnit : sourceUnits)
        syntax->tokenLists.add(lexSourceUnit(sourceUnit, compileScope.tokenPool, sink));
    List<const TokenList*> tokenListPointers;
    for (const TokenList& tokenList : syntax->tokenLists)
        tokenListPointers.add(&tokenList);
    syntax->sourceUnits = parseModule(
        makeConstArrayView(tokenListPointers.getBuffer(), tokenListPointers.getCount()),
        compileScope.arena,
        sink);
    for (const ParsedSourceUnit& parsedSourceUnit : syntax->sourceUnits)
        syntax->trees.add(&parsedSourceUnit.tree);

    const ConstArrayView<const SyntaxTree*> trees =
        makeConstArrayView(syntax->trees.getBuffer(), syntax->trees.getCount());
    CheckedModule module;
    module.syntax = syntax;
    module.binding = collectDeclarations(trees, importedModules, compileScope.arena);
    validateDeclarations(trees, module.binding, sink);
    for (const SyntaxTree* tree : trees)
        reportImportDeclarations(*tree, sink);
    checkDeclarations(compileScope, module.binding, sink);
    return module;
}

/// Get the binding of the core module in `compileScope`, and check the core module
/// first when the compile scope does not hold it yet.
///
const DeclBinding* getCoreModule(CompileScope& compileScope, DiagnosticSink* sink)
{
    if (compileScope.coreModule)
        return compileScope.coreModule;

    // The core module is written in the language, and the front end holds its text.
    // The text becomes a source file like any other, so that a diagnostic about a
    // declaration of the core module can show its place.
    //
    SourceManager* sourceManager = sink->getSourceManager();
    SourceFile* sourceFile = sourceManager->createSourceFileWithString(
        PathInfo::makeFromString("core module"),
        String(getTextOfCoreModule()));
    SourceView* sourceView = sourceManager->createSourceView(sourceFile, nullptr, SourceLoc());
    const SourceUnit sourceUnit = makePlainSourceUnit(sourceView);

    compileScope.coreModule = checkModuleWithImports(
                                  compileScope,
                                  makeConstArrayView(&sourceUnit, 1),
                                  ConstArrayView<const DeclBinding*>(),
                                  sink)
                                  .binding;
    return compileScope.coreModule;
}

} // namespace

CheckedModule checkModule(
    CompileScope& compileScope,
    ConstArrayView<SourceUnit> sourceUnits,
    DiagnosticSink* sink)
{
    const DeclBinding* coreModule = getCoreModule(compileScope, sink);
    return checkModuleWithImports(
        compileScope,
        sourceUnits,
        makeConstArrayView(&coreModule, 1),
        sink);
}

} // namespace SlangRemastered
