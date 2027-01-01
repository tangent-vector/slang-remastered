// slang-remastered-core-types.h
#pragma once

//
// This file names the types of the core module that the compiler knows by name.
//
// The core module declares its types in the language itself, as structs without
// fields. The compiler knows what some of those types stand for: the checker knows
// that a vector has elements that a member can name, lowering knows the type of the
// IR for each of them, and the shim of the remastered library knows the type of the
// AST. A *core type* is such a type, and each part of the compiler that knows the core
// types switches over the enumeration `CoreType`, so that a new core type is a new
// enumerator that each of those parts has to handle.
//

#include "slang-remastered/front-end/hir/slang-remastered-decls.h"
#include "slang-remastered/front-end/hir/slang-remastered-values.h"

namespace SlangRemastered
{

/// A core type: a type of the core module that the compiler knows by its name.
///
/// A *scalar core type* is a struct without generic parameters. A *generic core type*
/// is a generic struct, and a type of the program is such a struct at generic
/// arguments.
///
enum class CoreType : uint8_t
{
    //
    // The scalar core types
    //

    /// `Bool`, the type of the truth values.
    ///
    Bool,

    /// `Int`, the type of the signed integers of 32 bits.
    ///
    Int,

    /// `UInt`, the type of the unsigned integers of 32 bits.
    ///
    UInt,

    /// `Float`, the type of the floating-point numbers of 32 bits.
    ///
    Float,

    //
    // The generic core types
    //

    /// `Array<T, N>`, the type of the arrays of `N` elements of the type `T`.
    ///
    Array,

    /// `Vector<T, N>`, the type of the vectors of `N` elements of the type `T`.
    ///
    Vector,

    /// `RWStructuredBuffer<T>`, the type of the buffers of elements of the type `T`
    /// that a program can read and write.
    ///
    RWStructuredBuffer,

    /// `StructuredBuffer<T>`, the type of the buffers of elements of the type `T`
    /// that a program can read.
    ///
    StructuredBuffer,

    /// The number of core types, which is no core type.
    ///
    Count,
};

/// Get the name under which the core module declares `coreType`, which must be a core
/// type, and not `CoreType::Count`.
///
UnownedStringSlice getNameOfCoreType(CoreType coreType);

/// Is `coreType` a scalar core type?
///
bool isScalarCoreType(CoreType coreType);

/// Find the core type that the declaration of `binding` declares, where `coreModule` is
/// the binding of the core module.
///
/// Returns true, and sets `outCoreType`, when `binding` is a member of the core module
/// that has the name of a core type. Otherwise returns false and leaves `outCoreType`
/// as it is.
///
bool tryGetCoreTypeOfDeclaration(
    const DeclBinding* coreModule,
    const DeclBinding* binding,
    CoreType& outCoreType);

/// Find the core type that the type `type` is, where `coreModule` is the binding of
/// the core module: a scalar core type, or a generic core type at generic arguments.
///
/// Returns true, and sets `outCoreType`, when `type` is such a type. Otherwise returns
/// false and leaves `outCoreType` as it is.
///
bool tryGetCoreTypeOfType(const DeclBinding* coreModule, const Value* type, CoreType& outCoreType);

/// Is the type `type` the core type `coreType`, or that core type at generic arguments,
/// where `coreModule` is the binding of the core module?
///
bool isTypeOfCoreType(const DeclBinding* coreModule, const Value* type, CoreType coreType);

} // namespace SlangRemastered
