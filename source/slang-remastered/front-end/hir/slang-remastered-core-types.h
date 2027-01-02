// slang-remastered-core-types.h
#pragma once

///
/// This file names the structs of the core module that the compiler knows by name, and
/// declares the functions that find such a struct behind a declaration or a type.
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
/// A *scalar core type* is a struct without generic parameters, which is a type. A
/// *generic core type* is a generic struct, which is no type: a reference to it at
/// generic arguments is one, as `Vector<Int, 3>` is. A type is *of a core type* when it
/// is that scalar core type, or that generic core type at generic arguments.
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

    /// The number of core types, which is no core type.
    ///
    Count,
};

/// Get the name under which the core module declares `coreType`, which must be a core
/// type, and not `CoreType::Count`.
///
UnownedStringSlice getNameOfCoreType(CoreType coreType);

/// Is `coreType` a scalar core type, and no generic core type? `coreType` must be a
/// core type, and not `CoreType::Count`.
///
bool isScalarCoreType(CoreType coreType);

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
