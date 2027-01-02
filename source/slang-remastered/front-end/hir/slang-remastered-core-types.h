// slang-remastered-core-types.h
#pragma once

///
/// This file names the structs of the core module that the compiler knows by name, and
/// declares the functions that find such a struct behind a declaration or a type. It
/// also declares the functions that say what the compiler knows about a core type from
/// its enumerator alone: which of the three groups of core types it belongs to, which
/// sort of values a scalar core type has, and how many bits a value of one has at
/// least.
///
/// The core module declares its types in the language itself, as structs without
/// fields. The compiler gives some of those structs a meaning that their declarations
/// do not state, as it gives a vector the elements that a member term names. A *core
/// type* is such a struct.
///

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/hir/slang-remastered-values.h"

namespace SlangRemastered
{

/// A core type: a struct of the core module that the compiler knows by its name.
///
/// A *scalar core type* is a struct without generic parameters, which is a type, and
/// whose values are truth values or numbers. A *generic core type* is a generic struct,
/// which is no type: a reference to it at generic arguments is one, as `Vector<Int, 3>`
/// is. A *byte address buffer type* is a struct without generic parameters, which is a
/// type, and whose values are buffers of bytes. Each core type is of exactly one of the
/// three. A type is *of a core type* when it is that struct, or, for a generic core
/// type, that struct at generic arguments.
///
enum class CoreType : uint8_t
{
    //
    // The scalar core types
    //

    /// `Bool`, the type of the truth values.
    ///
    Bool,

    /// `Int8`, the type of the signed integers of 8 bits.
    ///
    Int8,

    /// `Int16`, the type of the signed integers of 16 bits.
    ///
    Int16,

    /// `Int32`, the type of the signed integers of 32 bits.
    ///
    Int32,

    /// `Int`, the type of the signed integers of the width with which a target computes
    /// by default. The width is at least that of `Int32` and at most that of `IntPtr`,
    /// and the compiler gives the type 32 bits on every target so far.
    ///
    Int,

    /// `IntPtr`, the type of the signed integers of the width of a pointer of the
    /// target.
    ///
    IntPtr,

    /// `Int64`, the type of the signed integers of 64 bits.
    ///
    Int64,

    /// `UInt8`, the type of the unsigned integers of 8 bits.
    ///
    UInt8,

    /// `UInt16`, the type of the unsigned integers of 16 bits.
    ///
    UInt16,

    /// `UInt32`, the type of the unsigned integers of 32 bits.
    ///
    UInt32,

    /// `UInt`, the type of the unsigned integers of the width of `Int`.
    ///
    UInt,

    /// `UIntPtr`, the type of the unsigned integers of the width of a pointer of the
    /// target.
    ///
    UIntPtr,

    /// `UInt64`, the type of the unsigned integers of 64 bits.
    ///
    UInt64,

    /// `Float16`, the type of the floating-point numbers of 16 bits.
    ///
    Float16,

    /// `Float32`, the type of the floating-point numbers of 32 bits. The core module
    /// declares `Float` as another name of it.
    ///
    Float32,

    /// `Float64`, the type of the floating-point numbers of 64 bits.
    ///
    Float64,

    //
    // The generic core types
    //

    /// `Array`. A type of it, `Array<T, N>`, is the type of the arrays of `N` elements
    /// of the type `T`.
    ///
    Array,

    /// `Vector`. A type of it, `Vector<T, N>`, is the type of the vectors of `N`
    /// elements of the type `T`.
    ///
    Vector,

    /// `RWStructuredBuffer`. A type of it, `RWStructuredBuffer<T>`, is the type of the
    /// buffers of elements of the type `T` that a program can read and write.
    ///
    RWStructuredBuffer,

    /// `StructuredBuffer`. A type of it, `StructuredBuffer<T>`, is the type of the
    /// buffers of elements of the type `T` that a program can read.
    ///
    StructuredBuffer,

    /// `ConstantBuffer`. A type of it, `ConstantBuffer<T>`, is the type of the buffers
    /// that hold one value of the type `T`, which a program can read.
    ///
    ConstantBuffer,

    /// `ParameterBlock`. A type of it, `ParameterBlock<T>`, is the type of the groups
    /// of program parameters that hold one value of the type `T`, which a program can
    /// read, and which a target can give a set of parameters of their own.
    ///
    ParameterBlock,

    //
    // The byte address buffer types
    //

    /// `ByteAddressBuffer`, the type of the buffers of bytes that a program can read.
    ///
    ByteAddressBuffer,

    /// `RWByteAddressBuffer`, the type of the buffers of bytes that a program can read
    /// and write.
    ///
    RWByteAddressBuffer,

    /// The number of core types, which is no core type.
    ///
    Count,
};

/// Get the name under which the core module declares `coreType`, which must be a core
/// type, and not `CoreType::Count`.
///
UnownedStringSlice getNameOfCoreType(CoreType coreType);

/// Is `coreType` a scalar core type? `coreType` must be a core type, and not
/// `CoreType::Count`.
///
bool isScalarCoreType(CoreType coreType);

/// Is `coreType` a generic core type? `coreType` must be a core type, and not
/// `CoreType::Count`.
///
bool isGenericCoreType(CoreType coreType);

/// Is `coreType` a byte address buffer type? `coreType` must be a core type, and not
/// `CoreType::Count`.
///
bool isByteAddressBufferCoreType(CoreType coreType);

/// The sort of a scalar core type, which says what the values of the type are.
///
enum class ScalarSort : uint8_t
{
    /// The truth values, which `Bool` has.
    ///
    TruthValue,

    /// Integers that can be negative.
    ///
    SignedInteger,

    /// Integers that cannot be negative.
    ///
    UnsignedInteger,

    /// Floating-point numbers.
    ///
    FloatingPoint,
};

/// Get the sort of `coreType`, which must be a scalar core type.
///
ScalarSort getSortOfScalarCoreType(CoreType coreType);

/// Is `sort` a sort of integers, signed or unsigned?
///
bool isIntegerSort(ScalarSort sort);

/// Get the least number of bits that a value of `coreType` has on any target.
/// `coreType` must be a scalar core type whose values are numbers, and not `Bool`.
///
/// A value of `Int`, `UInt`, `IntPtr` or `UIntPtr` has at least that number of bits,
/// and can have more on a target. A value of any other such type has exactly that
/// number.
///
Index getLeastBitCountOfScalarCoreType(CoreType coreType);

/// Get the largest integer that a value of `coreType` holds on every target. `coreType`
/// must be a scalar core type whose values are integers.
///
uint64_t getLargestIntegerOfScalarCoreType(CoreType coreType);

/// Find the core type that the declaration of `binding` declares, where `coreModule` is
/// the binding of the core module.
///
/// Returns true, and sets `outCoreType`, when `binding` is the member of the core
/// module that declares a core type: the struct with the name of that core type.
/// Otherwise returns false and leaves `outCoreType` as it is.
///
bool tryGetCoreTypeOfDeclaration(
    const DeclBinding* coreModule,
    const DeclBinding* binding,
    CoreType& outCoreType);

/// Find the core type that the type `type` is of, where `coreModule` is the binding of
/// the core module.
///
/// Returns true, and sets `outCoreType`, when `type` is of a core type. Otherwise
/// returns false and leaves `outCoreType` as it is.
///
bool tryGetCoreTypeOfType(const DeclBinding* coreModule, const Value* type, CoreType& outCoreType);

/// Is the type `type` of the core type `coreType`, where `coreModule` is the binding of
/// the core module?
///
bool isTypeOfCoreType(const DeclBinding* coreModule, const Value* type, CoreType coreType);

} // namespace SlangRemastered
