// slang-remastered-shim-base-language-module.cpp
#include "slang/slang-front-end.h"

//
// This file defines `createBaseLanguageModuleInScope()` for the remastered library. The
// declaration of the function says what a base-language module is.
//
// The members of a base-language module are declarations of the compiler's AST. The
// remastered front end does not use that AST, so it has no declarations of its own to give
// the module. The module holds one declaration for each base type, which the AST builder
// needs before it can hand out that base type.
//

#include "slang/ast/slang-ast-builder.h"
#include "slang/ast/slang-ast-decl.h"
#include "slang/ast/slang-ast-modifier.h"
#include "slang/slang-base-type-info.h"

namespace Slang
{

ModuleDecl* createBaseLanguageModuleInScope(ASTBuilder* astBuilder, Scope* scope)
{
    ModuleDecl* moduleDecl = astBuilder->create<ModuleDecl>();

    // The shim and the common objects ask the AST builder for base types. The shim, for
    // example, gives the declaration of an entry point the result type `void`, and gives
    // the extents of a thread group size the type `int`. The AST builder hands out a base
    // type only once a declaration with a modifier for that base type is registered with
    // it, which the legacy front end does when it loads its core module. We declare each
    // base type here instead, under the name that the compiler prints for it.
    // `BaseType::CountOfPrimitives` is the number of base types, and the enumerators
    // before it are the base types.
    //
    for (Index tag = 0; tag < Index(BaseType::CountOfPrimitives); tag++)
    {
        const BaseType baseType = BaseType(tag);
        auto baseTypeDecl = astBuilder->create<StructDecl>();
        baseTypeDecl->nameAndLoc.name =
            astBuilder->getNamePool()->getName(String(BaseTypeInfo::asText(baseType)));
        auto baseTypeModifier = astBuilder->create<BuiltinTypeModifier>();
        baseTypeModifier->tag = baseType;
        baseTypeDecl->modifiers.first = baseTypeModifier;
        moduleDecl->addMember(baseTypeDecl);
        astBuilder->getSharedASTBuilder()->registerBuiltinDecl(baseTypeDecl, baseTypeModifier);
    }

    // We make the module the container declaration of `scope`, as the declaration of this
    // function requires of every definition.
    //
    scope->containerDecl = moduleDecl;
    return moduleDecl;
}

} // namespace Slang
