// slang-remastered-shim-base-language-module.cpp
#include "slang/slang-front-end.h"

//
// This file defines `createBaseLanguageModuleInScope()` for the remastered library. The
// declaration of the function says what a base-language module is.
//
// The members of a base-language module are declarations of the compiler's AST. The
// remastered front end does not use that AST, so it has no declarations of its own to
// give the module. The module holds the declarations that the AST builder needs before
// it can hand out a type of the AST: one for each base type, one for each type, generic
// or not, that the shim describes a type of the remastered front end with, and one for
// the type that names the default layout rules of a constant buffer.
//

#include "slang/ast/slang-ast-builder.h"
#include "slang/ast/slang-ast-decl.h"
#include "slang/ast/slang-ast-modifier.h"
#include "slang/slang-base-type-info.h"

namespace Slang
{

///
/// The AST builder makes a type such as a vector type as a reference to a declaration
/// that is registered under a *magic name*. The magic name is also the name of the
/// class of the AST that such a type is an object of.
///

/// Create the declaration of a struct with the name `name`, for registration under the
/// magic name `magicName`, which must name a class of types of the AST.
///
/// Returns the declaration, which has a modifier that states the magic name. The
/// declaration has no parent yet, and is not registered with the AST builder yet. The
/// caller gives a generic struct its parent before it registers the struct, as
/// `registerMagicStructDecl()` requires.
///
static StructDecl* createMagicStructDecl(
    ASTBuilder* astBuilder,
    const char* name,
    const char* magicName)
{
    auto structDecl = astBuilder->create<StructDecl>();
    structDecl->nameAndLoc.name = astBuilder->getNamePool()->getName(name);
    auto magicTypeModifier = astBuilder->create<MagicTypeModifier>();
    magicTypeModifier->magicName = magicName;
    magicTypeModifier->magicNodeType = astBuilder->findSyntaxClass(UnownedStringSlice(magicName));
    SLANG_ASSERT(magicTypeModifier->magicNodeType);
    structDecl->modifiers.first = magicTypeModifier;
    return structDecl;
}

/// Register `structDecl`, which `createMagicStructDecl()` created, with the AST builder
/// under its magic name.
///
/// The AST builder registers the parent of a declaration whose parent is a generic
/// declaration, so that a type of a generic struct is a reference to the generic
/// declaration at generic arguments. The generic declaration of a generic struct must
/// therefore be the parent of `structDecl` before this call, and a struct that is not
/// generic must have no generic declaration as its parent.
///
static void registerMagicStructDecl(ASTBuilder* astBuilder, StructDecl* structDecl)
{
    auto magicTypeModifier = structDecl->findModifier<MagicTypeModifier>();
    SLANG_ASSERT(magicTypeModifier);
    astBuilder->getSharedASTBuilder()->registerMagicDecl(structDecl, magicTypeModifier);
}

/// Add to `moduleDecl` the declaration of a struct with the name `name` that is not
/// generic, and register it with the AST builder under the magic name `magicName`,
/// which must name a class of types of the AST.
///
static void addMagicStruct(
    ASTBuilder* astBuilder,
    ModuleDecl* moduleDecl,
    const char* name,
    const char* magicName)
{
    StructDecl* structDecl = createMagicStructDecl(astBuilder, name, magicName);
    moduleDecl->addMember(structDecl);
    registerMagicStructDecl(astBuilder, structDecl);
}

/// The generic parameter that a generic struct of the base-language module declares
/// after the type parameter that takes its element type.
///
enum class SecondGenericParam
{
    /// The struct declares no second generic parameter.
    ///
    None,

    /// A value parameter of the type `int`, which takes an element count.
    ///
    ElementCount,

    /// A type parameter, which takes the type that names the rules by which the program
    /// layer lays out the element.
    ///
    LayoutType,
};

/// Add to `moduleDecl` the declaration of a generic struct with the name `name`, and
/// register it with the AST builder under the magic name `magicName`, which must name a
/// class of types of the AST.
///
/// The generic declaration has a type parameter, which takes the element type, and
/// after it the generic parameter that `secondGenericParam` names.
///
static void addMagicGenericStruct(
    ASTBuilder* astBuilder,
    ModuleDecl* moduleDecl,
    const char* name,
    const char* magicName,
    SecondGenericParam secondGenericParam)
{
    auto namePool = astBuilder->getNamePool();
    auto genericDecl = astBuilder->create<GenericDecl>();

    auto elementTypeParamDecl = astBuilder->create<GenericTypeParamDecl>();
    elementTypeParamDecl->nameAndLoc.name = namePool->getName("T");
    elementTypeParamDecl->parameterIndex = 0;
    genericDecl->addMember(elementTypeParamDecl);

    switch (secondGenericParam)
    {
    case SecondGenericParam::None:
        break;

    case SecondGenericParam::ElementCount:
        {
            auto elementCountParamDecl = astBuilder->create<GenericValueParamDecl>();
            elementCountParamDecl->nameAndLoc.name = namePool->getName("N");
            elementCountParamDecl->type.type = astBuilder->getIntType();
            elementCountParamDecl->parameterIndex = 1;
            genericDecl->addMember(elementCountParamDecl);
            break;
        }

    case SecondGenericParam::LayoutType:
        {
            auto layoutTypeParamDecl = astBuilder->create<GenericTypeParamDecl>();
            layoutTypeParamDecl->nameAndLoc.name = namePool->getName("L");
            layoutTypeParamDecl->parameterIndex = 1;
            genericDecl->addMember(layoutTypeParamDecl);
            break;
        }
    }

    // A generic declaration holds the declaration that its parameters apply to as its
    // inner declaration, and has the name of that declaration.
    //
    StructDecl* structDecl = createMagicStructDecl(astBuilder, name, magicName);
    genericDecl->inner = structDecl;
    structDecl->parentDecl = genericDecl;
    genericDecl->nameAndLoc = structDecl->nameAndLoc;
    moduleDecl->addMember(genericDecl);

    registerMagicStructDecl(astBuilder, structDecl);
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
    // struct of the program, such a type can be an array, a vector, a structured
    // buffer, a constant buffer, a parameter block or a byte address buffer, and the
    // AST builder hands out each of those only once a declaration is registered under
    // the magic name of its class. We declare each under the name that the legacy
    // language gives it, which the compiler prints when it describes such a type to a
    // user. The element count parameter has the type `int`, so these declarations
    // follow the base types.
    //
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "Array",
        "ArrayExpressionType",
        SecondGenericParam::ElementCount);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "vector",
        "VectorExpressionType",
        SecondGenericParam::ElementCount);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "StructuredBuffer",
        "HLSLSizedStructuredBufferType",
        SecondGenericParam::None);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "RWStructuredBuffer",
        "HLSLSizedRWStructuredBufferType",
        SecondGenericParam::None);
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "ParameterBlock",
        "ParameterBlockType",
        SecondGenericParam::None);

    // The type of a constant buffer of the AST states, after the element type, a type
    // that names the rules by which the program layer lays out the element. The shim
    // gives every constant buffer the type that names the default rules, which the AST
    // builder hands out once a struct is registered under its magic name.
    //
    addMagicGenericStruct(
        astBuilder,
        moduleDecl,
        "ConstantBuffer",
        "ConstantBufferType",
        SecondGenericParam::LayoutType);
    addMagicStruct(astBuilder, moduleDecl, "DefaultDataLayout", "DefaultDataLayoutType");

    // The two byte address buffers take no generic argument.
    //
    addMagicStruct(astBuilder, moduleDecl, "ByteAddressBuffer", "HLSLSizedByteAddressBufferType");
    addMagicStruct(
        astBuilder,
        moduleDecl,
        "RWByteAddressBuffer",
        "HLSLSizedRWByteAddressBufferType");

    // We make the module the container declaration of `scope`, as the declaration of this
    // function requires of every definition.
    //
    scope->containerDecl = moduleDecl;
    return moduleDecl;
}

} // namespace Slang
