// slang-remastered-core-types.cpp
#include "slang-remastered/front-end/hir/slang-remastered-core-types.h"

//
// This file finds the core type that a declaration declares, or that a type is of, by
// the name of the declaration. The names are those of the text of the core module,
// which `checker/slang-remastered-core-module.cpp` holds.
//
// The file also holds what the compiler knows about each core type from its enumerator
// alone, in `getInfoOfCoreType`. A new core type gets its case there.
//

namespace SlangRemastered
{

namespace
{

/// A group of core types. Each core type belongs to exactly one of the three groups,
/// which the documentation of `CoreType` defines.
///
enum class GroupOfCoreTypes : uint8_t
{
    /// The scalar core types.
    ///
    Scalar,

    /// The generic core types.
    ///
    Generic,

    /// The byte address buffer types.
    ///
    ByteAddressBuffer,
};

/// What the compiler knows about a core type from its enumerator alone.
///
struct InfoOfCoreType
{
    /// The name under which the core module declares the core type.
    ///
    const char* name = nullptr;

    /// The group of core types that the core type belongs to.
    ///
    GroupOfCoreTypes group = GroupOfCoreTypes::Scalar;

    /// The sort of a scalar core type. The field means nothing for any other core type.
    ///
    ScalarSort sort = ScalarSort::TruthValue;

    /// The least number of bits that a value of a scalar core type of numbers has on
    /// any target. The field means nothing for `Bool` and for a core type that is no
    /// scalar core type.
    ///
    Index leastBitCount = 0;
};

/// Make the information about the scalar core type with the name `name` and the sort
/// `sort`, whose values have `leastBitCount` bits at least on every target.
///
InfoOfCoreType makeInfoOfScalarCoreType(const char* name, ScalarSort sort, Index leastBitCount)
{
    InfoOfCoreType info;
    info.name = name;
    info.group = GroupOfCoreTypes::Scalar;
    info.sort = sort;
    info.leastBitCount = leastBitCount;
    return info;
}

/// Make the information about the generic core type with the name `name`.
///
InfoOfCoreType makeInfoOfGenericCoreType(const char* name)
{
    InfoOfCoreType info;
    info.name = name;
    info.group = GroupOfCoreTypes::Generic;
    return info;
}

/// Make the information about the byte address buffer type with the name `name`.
///
InfoOfCoreType makeInfoOfByteAddressBufferType(const char* name)
{
    InfoOfCoreType info;
    info.name = name;
    info.group = GroupOfCoreTypes::ByteAddressBuffer;
    return info;
}

/// Get the information about `coreType`, which must be a core type, and not
/// `CoreType::Count`.
///
InfoOfCoreType getInfoOfCoreType(CoreType coreType)
{
    switch (coreType)
    {
    case CoreType::Bool:
        return makeInfoOfScalarCoreType("Bool", ScalarSort::TruthValue, 0);

    case CoreType::Int8:
        return makeInfoOfScalarCoreType("Int8", ScalarSort::SignedInteger, 8);
    case CoreType::Int16:
        return makeInfoOfScalarCoreType("Int16", ScalarSort::SignedInteger, 16);
    case CoreType::Int32:
        return makeInfoOfScalarCoreType("Int32", ScalarSort::SignedInteger, 32);
    case CoreType::Int:
        return makeInfoOfScalarCoreType("Int", ScalarSort::SignedInteger, 32);
    case CoreType::IntPtr:
        return makeInfoOfScalarCoreType("IntPtr", ScalarSort::SignedInteger, 32);
    case CoreType::Int64:
        return makeInfoOfScalarCoreType("Int64", ScalarSort::SignedInteger, 64);

    case CoreType::UInt8:
        return makeInfoOfScalarCoreType("UInt8", ScalarSort::UnsignedInteger, 8);
    case CoreType::UInt16:
        return makeInfoOfScalarCoreType("UInt16", ScalarSort::UnsignedInteger, 16);
    case CoreType::UInt32:
        return makeInfoOfScalarCoreType("UInt32", ScalarSort::UnsignedInteger, 32);
    case CoreType::UInt:
        return makeInfoOfScalarCoreType("UInt", ScalarSort::UnsignedInteger, 32);
    case CoreType::UIntPtr:
        return makeInfoOfScalarCoreType("UIntPtr", ScalarSort::UnsignedInteger, 32);
    case CoreType::UInt64:
        return makeInfoOfScalarCoreType("UInt64", ScalarSort::UnsignedInteger, 64);

    case CoreType::Float16:
        return makeInfoOfScalarCoreType("Float16", ScalarSort::FloatingPoint, 16);
    case CoreType::Float32:
        return makeInfoOfScalarCoreType("Float32", ScalarSort::FloatingPoint, 32);
    case CoreType::Float64:
        return makeInfoOfScalarCoreType("Float64", ScalarSort::FloatingPoint, 64);

    case CoreType::Array:
        return makeInfoOfGenericCoreType("Array");
    case CoreType::Vector:
        return makeInfoOfGenericCoreType("Vector");
    case CoreType::RWStructuredBuffer:
        return makeInfoOfGenericCoreType("RWStructuredBuffer");
    case CoreType::StructuredBuffer:
        return makeInfoOfGenericCoreType("StructuredBuffer");
    case CoreType::ConstantBuffer:
        return makeInfoOfGenericCoreType("ConstantBuffer");
    case CoreType::ParameterBlock:
        return makeInfoOfGenericCoreType("ParameterBlock");

    case CoreType::ByteAddressBuffer:
        return makeInfoOfByteAddressBufferType("ByteAddressBuffer");
    case CoreType::RWByteAddressBuffer:
        return makeInfoOfByteAddressBufferType("RWByteAddressBuffer");

    case CoreType::Count:
        break;
    }
    SLANG_UNREACHABLE("a core type that the compiler knows nothing about");
}

} // namespace

UnownedStringSlice getNameOfCoreType(CoreType coreType)
{
    return UnownedStringSlice(getInfoOfCoreType(coreType).name);
}

bool isScalarCoreType(CoreType coreType)
{
    return getInfoOfCoreType(coreType).group == GroupOfCoreTypes::Scalar;
}

bool isGenericCoreType(CoreType coreType)
{
    return getInfoOfCoreType(coreType).group == GroupOfCoreTypes::Generic;
}

bool isByteAddressBufferCoreType(CoreType coreType)
{
    return getInfoOfCoreType(coreType).group == GroupOfCoreTypes::ByteAddressBuffer;
}

ScalarSort getSortOfScalarCoreType(CoreType coreType)
{
    const InfoOfCoreType info = getInfoOfCoreType(coreType);
    SLANG_ASSERT(info.group == GroupOfCoreTypes::Scalar);
    return info.sort;
}

bool isIntegerSort(ScalarSort sort)
{
    switch (sort)
    {
    case ScalarSort::SignedInteger:
    case ScalarSort::UnsignedInteger:
        return true;
    default:
        return false;
    }
}

Index getLeastBitCountOfScalarCoreType(CoreType coreType)
{
    const InfoOfCoreType info = getInfoOfCoreType(coreType);
    SLANG_ASSERT(info.group == GroupOfCoreTypes::Scalar);
    SLANG_ASSERT(info.sort != ScalarSort::TruthValue);
    return info.leastBitCount;
}

uint64_t getLargestIntegerOfScalarCoreType(CoreType coreType)
{
    const ScalarSort sort = getSortOfScalarCoreType(coreType);
    SLANG_ASSERT(isIntegerSort(sort));

    // One bit of a signed integer states its sign, and the others state its magnitude.
    //
    Index bitCountOfMagnitude = getLeastBitCountOfScalarCoreType(coreType);
    if (sort == ScalarSort::SignedInteger)
        bitCountOfMagnitude--;

    // A shift by the width of its operand has no defined result, so the largest integer
    // of 64 bits is written out.
    //
    if (bitCountOfMagnitude == 64)
        return ~uint64_t(0);
    return (uint64_t(1) << bitCountOfMagnitude) - 1;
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
    // A type of a core type without generic parameters is the reference to its struct,
    // and a type of a generic core type is a `SpecializedValue` of its struct. Both are
    // paths to a declaration of the core module.
    //
    const bool isPathToDeclaration = isValueOfClass(type, ValueClass::DirectDeclRef) ||
                                     isValueOfClass(type, ValueClass::SpecializedValue);
    if (!isPathToDeclaration)
        return false;

    CoreType coreType = CoreType::Count;
    if (!tryGetCoreTypeOfDeclaration(coreModule, getBindingOfPath(type), coreType))
        return false;

    // A generic core type without generic arguments is no type, and any other core type
    // takes no generic arguments.
    //
    const bool needsGenericArguments = isGenericCoreType(coreType);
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
