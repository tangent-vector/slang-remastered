// slang-remastered-shim-base-language-module.cpp
#include "slang/slang-front-end.h"

//
// This file defines `createBaseLanguageModuleInScope()` for the remastered library. The
// declaration of the function says what a base-language module is.
//
// The members of a base-language module are declarations of the compiler's AST. The
// remastered front end does not use that AST, so it has no declarations of its own to
// give the module. The module holds the declarations that the AST builder needs before
// it can hand out a type of the AST: one for each base type, and one for each generic
// type that the shim describes a type of the remastered front end with.
//

#include "slang/ast/slang-ast-builder.h"
#include "slang/ast/slang-ast-decl.h"
#include "slang/ast/slang-ast-modifier.h"
#include "slang/slang-base-type-info.h"

namespace Slang
{

/// Whether a generic struct of the base-language module declares a parameter for an
/// element count.
///
enum class ElementCountParam
{
    NotDeclared,
    Declared,
};

/// Add to `moduleDecl` the declaration of a generic struct with the name `name`, and
/// register it with the AST builder under the magic name `magicName`.
///
/// The AST builder makes a type such as a vector type as a reference to a generic
/// declaration that is registered under a *magic name*, at generic arguments. The magic
/// name is also the name of the class of the AST that such a type is an object of, so
/// `magicName` must name a class of types of the AST.
///
/// The generic declaration has a type parameter, which takes the element type. For
/// `ElementCountParam::Declared`, it has a value parameter of the type `int` after it,
/// which takes the element count.
///
static void addMagicGenericStruct(
    ASTBuilder* astBuilder,
    ModuleDecl* moduleDecl,
    const char* name,
    const char* magicName,
    ElementCountParam elementCountParam)
{
    auto namePool = astBuilder->getNamePool();
    auto genericDecl = astBuilder->create<GenericDecl>();

    auto elementTypeParamDecl = astBuilder->create<GenericTypeParamDecl>();
    elementTypeParamDecl->nameAndLoc.name = namePool->getName("T");
    elementTypeParamDecl->parameterIndex = 0;
    genericDecl->addMember(elementTypeParamDecl);

    if (elementCountParam == ElementCountParam::Declared)
    {
        auto elementCountParamDecl = astBuilder->create<GenericValueParamDecl>();
        elementCountParamDecl->nameAndLoc.name = namePool->getName("N");
        elementCountParamDecl->type.type = astBuilder->getIntType();
        elementCountParamDecl->parameterIndex = 1;
        genericDecl->addMember(elementCountParamDecl);
    }

    auto structDecl = astBuilder->create<StructDecl>();
    structDecl->nameAndLoc.name = namePool->getName(name);
    auto magicTypeModifier = astBuilder->create<MagicTypeModifier>();
    magicTypeModifier->magicName = magicName;
    magicTypeModifier->magicNodeType = astBuilder->findSyntaxClass(UnownedStringSlice(magicName));
    SLANG_ASSERT(magicTypeModifier->magicNodeType);
    structDecl->modifiers.first = magicTypeModifier;

    // A generic declaration holds the declaration that its parameters apply to as its
    // inner declaration, and has the name of that declaration.
    //
    genericDecl->inner = structDecl;
    structDecl->parentDecl = genericDecl;
    genericDecl->nameAndLoc = structDecl->nameAndLoc;
    moduleDecl->addMember(genericDecl);

    astBuilder->getSharedASTBuilder()->registerMagicDecl(structDecl, magicTypeModifier);
}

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

    // The shim describes to the program layer the type of each parameter of a program
    // of the remastered front end, as a type of the AST. Besides a base type and a
    // struct of the program, such a type can be an array, a vector or a structured
    // buffer, and the AST builder hands out each of those three only once a generic
    // declaration is registered under the magic name of its class. We declare each
    // under the name that the legacy language gives it, which the compiler prints when
    // it describes such a type to a user. The element count parameter has the type
    // `int`, so these declarations follow the base types.
    //
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "Array",
        "ArrayExpressionType",
        ElementCountParam::Declared);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "vector",
        "VectorExpressionType",
        ElementCountParam::Declared);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "StructuredBuffer",
        "HLSLSizedStructuredBufferType",
        ElementCountParam::NotDeclared);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "RWStructuredBuffer",
        "HLSLSizedRWStructuredBufferType",
        ElementCountParam::NotDeclared);

    // We make the module the container declaration of `scope`, as the declaration of this
    // function requires of every definition.
    //
    scope->containerDecl = moduleDecl;
    return moduleDecl;
}

} // namespace Slang
