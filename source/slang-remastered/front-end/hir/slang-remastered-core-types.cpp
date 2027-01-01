// slang-remastered-core-types.cpp
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"

//
// This file finds the core type that a declaration or a type is, by the name of the
// declaration. The names are those of the text of the core module, which
// `checker/slang-remastered-core-module.cpp` holds.
//

namespace SlangRemastered
{

UnownedStringSlice getNameOfCoreType(CoreType coreType)
{
    switch (coreType)
    {
    case CoreType::Bool:
        return UnownedStringSlice("Bool");
    case CoreType::Int:
        return UnownedStringSlice("Int");
    case CoreType::UInt:
        return UnownedStringSlice("UInt");
    case CoreType::Float:
        return UnownedStringSlice("Float");
    case CoreType::Array:
        return UnownedStringSlice("Array");
    case CoreType::Vector:
        return UnownedStringSlice("Vector");
    case CoreType::RWStructuredBuffer:
        return UnownedStringSlice("RWStructuredBuffer");
    case CoreType::StructuredBuffer:
        return UnownedStringSlice("StructuredBuffer");
    case CoreType::Count:
        break;
    }
    SLANG_UNREACHABLE("a core type that has no name");
}

bool isScalarCoreType(CoreType coreType)
{
    switch (coreType)
    {
    case CoreType::Bool:
    case CoreType::Int:
    case CoreType::UInt:
    case CoreType::Float:
        return true;

    default:
        return false;
    }
}

bool tryGetCoreTypeOfDeclaration(
    const DeclBinding* coreModule,
    const DeclBinding* binding,
    CoreType& outCoreType)
{
    SLANG_ASSERT(coreModule);
    if (binding->scope != coreModule->content->memberScope)
        return false;

    // A core type is a struct: the core module can declare an alias or a function
    // with the name of no core type, and only a struct stands for one.
    //
    if (getLeafContent(binding)->contentClass != DeclContentClass::Struct)
        return false;
    for (Index i = 0; i < Index(CoreType::Count); i++)
    {
        const CoreType coreType = CoreType(i);
        if (binding->name != getNameOfCoreType(coreType))
            continue;
        outCoreType = coreType;
        return true;
    }
    return false;
}

bool tryGetCoreTypeOfType(const DeclBinding* coreModule, const Value* type, CoreType& outCoreType)
{
    // A scalar core type is the reference to its struct, and a generic core type at
    // generic arguments is a `SpecializedValue` of its struct. Both are paths to a
    // declaration of the core module.
    //
    const bool isPathToDeclaration = isValueOfClass(type, ValueClass::DirectDeclRef) ||
                                     isValueOfClass(type, ValueClass::SpecializedValue);
    if (!isPathToDeclaration)
        return false;

    CoreType coreType = CoreType::Count;
    if (!tryGetCoreTypeOfDeclaration(coreModule, getBindingOfPath(type), coreType))
        return false;

    // A generic struct without its generic arguments is no type.
    //
    const bool statesGenericArguments = isValueOfClass(type, ValueClass::SpecializedValue);
    if (isScalarCoreType(coreType) == statesGenericArguments)
        return false;
    outCoreType = coreType;
    return true;
}

bool isTypeOfCoreType(const DeclBinding* coreModule, const Value* type, CoreType coreType)
{
    CoreType coreTypeOfType = CoreType::Count;
    if (!tryGetCoreTypeOfType(coreModule, type, coreTypeOfType))
        return false;
    return coreTypeOfType == coreType;
}

} // namespace SlangRemastered
