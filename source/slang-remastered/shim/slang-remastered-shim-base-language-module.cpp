// slang-remastered-shim-base-language-module.cpp
#include "slang/slang-front-end.h"

//
// This file defines `createBaseLanguageModuleInScope()` for the remastered library. The
// declaration of the function says what a base-language module is.
//
// The members of a base-language module are declarations of the compiler's AST. The
// remastered front end does not use that AST, so it has no declarations of its own to give
// the module. The module holds only the declarations of builtin types that the shim needs
// in order to describe a module to the program layer, as
// `slang-remastered-shim-compile.cpp` explains.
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

    // The program layer asks the AST builder for the base types, such as `void` and
    // `int`, in many places: the shim describes an entry point as a function whose result
    // type is `void`, and the layout of a program counts with values of the type `int`.
    // The AST builder hands out a base type only once a declaration with a modifier for
    // that base type is registered with it, which the legacy front end does when it loads
    // its core module. We declare each base type here instead, under the name that the
    // compiler prints for it. `BaseType::CountOfPrimitives` is the number of base types,
    // and the enumerators before it are the base types.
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

    // We make the module the container declaration of `scope` because the declaration of
    // this function requires it of every definition, whether or not the module has members.
    //
    scope->containerDecl = moduleDecl;
    return moduleDecl;
}

} // namespace Slang
