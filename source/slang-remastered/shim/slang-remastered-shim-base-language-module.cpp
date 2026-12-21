// slang-remastered-shim-base-language-module.cpp
#include "slang/slang-front-end.h"

//
// This file defines `createBaseLanguageModuleInScope()` for the remastered library. The
// declaration of the function says what a base-language module is.
//
// The members of a base-language module are declarations of the compiler's AST. The
// remastered front end does not use that AST, so it has no declarations to give the module,
// and this definition creates a module without members.
//

#include "slang/ast/slang-ast-builder.h"
#include "slang/ast/slang-ast-decl.h"

namespace Slang
{

ModuleDecl* createBaseLanguageModuleInScope(ASTBuilder* astBuilder, Scope* scope)
{
    ModuleDecl* moduleDecl = astBuilder->create<ModuleDecl>();

    // We make the module the container declaration of `scope` because the declaration of
    // this function requires it of every definition, whether or not the module has members.
    //
    scope->containerDecl = moduleDecl;

    return moduleDecl;
}

} // namespace Slang
