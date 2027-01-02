// slang-remastered-core-types.cpp
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"

//
// This file finds the core type that a declaration declares, or that a type is of, by
// the name of the declaration. The names are those of the text of the core module,
// which `checker/slang-remastered-core-module.cpp` holds.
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

    case CoreType::Array:
    case CoreType::Vector:
    case CoreType::RWStructuredBuffer:
    case CoreType::StructuredBuffer:
        return false;

    case CoreType::Count:
        break;
    }
    SLANG_UNREACHABLE("a core type that is neither scalar nor generic");
}

bool tryGetCoreTypeOfDeclaration(
    const DeclBinding* coreModule,
    const DeclBinding* binding,
    CoreType& outCoreType)
{
    SLANG_ASSERT(coreModule);
    if (binding->scope != coreModule->content->memberScope)
        return false;
    for (Index i = 0; i < Index(CoreType::Count); i++)
    {
        const CoreType coreType = CoreType(i);
        if (binding->name != getNameOfCoreType(coreType))
            continue;

        // The core module declares each core type as a struct, and it declares nothing
        // else under the name of a core type.
        //
        SLANG_ASSERT(getLeafContent(binding)->contentClass == DeclContentClass::Struct);
        outCoreType = coreType;
        return true;
    }
    return false;
}

bool tryGetCoreTypeOfType(const DeclBinding* coreModule, const Value* type, CoreType& outCoreType)
{
    // A type of a scalar core type is the reference to its struct, and a type of a
    // generic core type is a `SpecializedValue` of its struct. Both are paths to a
    // declaration of the core module.
    //
    const bool isPathToDeclaration = isValueOfClass(type, ValueClass::DirectDeclRef) ||
                                     isValueOfClass(type, ValueClass::SpecializedValue);
    if (!isPathToDeclaration)
        return false;

    CoreType coreType = CoreType::Count;
    if (!tryGetCoreTypeOfDeclaration(coreModule, getBindingOfPath(type), coreType))
        return false;

    // A generic core type without generic arguments is no type, and a scalar core type
    // takes no generic arguments.
    //
    const bool needsGenericArguments = !isScalarCoreType(coreType);
    const bool statesGenericArguments = isValueOfClass(type, ValueClass::SpecializedValue);
    if (needsGenericArguments != statesGenericArguments)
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
