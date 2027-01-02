// slang-remastered-core-module.cpp
#include "slang-remastered/front-end/checker/slang-remastered-module.h"

//
// This file holds the text of the core module, as a string literal. The text is
// written in the language that the front end implements, and `checkModule` checks it
// like the text of any other module.
//
// The text is written as several string literals, which the C++ compiler joins into
// one, because a C++ compiler can limit the size of a single string literal. A literal
// ends and the next begins between two sections of the text.
//

namespace SlangRemastered
{

namespace
{

const char kTextOfCoreModule[] =
    R"slang(#language slang remastered
module core;

//
// The interfaces of the scalar types
//
// Each operator of the scalar types is one generic function, whose type parameter takes
// each scalar type that has the operator. An interface below names those types, as the
// constraint of such a parameter. It states no requirement, because the compiler knows
// what each operator does for each of the types.
//
// The attribute `[sealed]` says that only a declaration of this module states a
// conformance to the interface.
//

/// The interface of the scalar types of numbers, which have the arithmetic operators
/// and the comparisons.
///
[sealed]
public interface __BuiltinArithmeticType {}

/// The interface of the scalar types of integers, which also have the remainder, the
/// bitwise operators and the shifts.
///
[sealed]
public interface __BuiltinIntegerType {}

//
// The scalar types
//
// Each scalar type but `Bool` declares a constructor from a value of each of those
// types, itself included. Such a constructor has no body, because it stands for a
// conversion that the compiler knows. `Bool` declares no constructor, and no
// constructor takes a `Bool`: the compiler does not support a conversion to or from
// `Bool` yet.
//

/// The type of the truth values `true` and `false`.
///
public struct Bool {}

/// The type of the signed integers of 8 bits.
///
public struct Int8 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the signed integers of 16 bits.
///
public struct Int16 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the signed integers of 32 bits.
///
public struct Int32 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the signed integers of the width with which a target computes by
/// default. The width is at least that of `Int32` and at most that of `IntPtr`.
///
public struct Int : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the signed integers of the width of a pointer of the target.
///
public struct IntPtr : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the signed integers of 64 bits.
///
public struct Int64 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of 8 bits.
///
public struct UInt8 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of 16 bits.
///
public struct UInt16 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of 32 bits.
///
public struct UInt32 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of the width of `Int`.
///
public struct UInt : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of the width of a pointer of the target.
///
public struct UIntPtr : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the unsigned integers of 64 bits.
///
public struct UInt64 : __BuiltinArithmeticType, __BuiltinIntegerType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the floating-point numbers of 16 bits.
///
public struct Float16 : __BuiltinArithmeticType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the floating-point numbers of 32 bits.
///
public struct Float32 : __BuiltinArithmeticType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

/// The type of the floating-point numbers of 64 bits.
///
public struct Float64 : __BuiltinArithmeticType
{
    init(value: Int8);
    init(value: Int16);
    init(value: Int32);
    init(value: Int);
    init(value: IntPtr);
    init(value: Int64);
    init(value: UInt8);
    init(value: UInt16);
    init(value: UInt32);
    init(value: UInt);
    init(value: UIntPtr);
    init(value: UInt64);
    init(value: Float16);
    init(value: Float32);
    init(value: Float64);
}

//
// The types with elements
//
// A subscript term names an element of a value of each of these types, and a member
// term names elements of a vector by the letters of their positions, as `v.xy` does.
// The compiler gives both kinds of term their meaning, so the structs declare no
// subscript and no member for them.
//

/// The type of the arrays of `N` elements of the type `T`, which is also written
/// `T[N]`.
///
public struct Array<T, let N : Int> {}

/// The type of the vectors of `N` elements of the type `T`.
///
public struct Vector<T, let N : Int> {}

/// The type of the buffers of elements of the type `T` that a program reads and writes.
///
public struct RWStructuredBuffer<T> {}

/// The type of the buffers of elements of the type `T` that a program reads.
///
public struct StructuredBuffer<T> {}

//
// Other names of the scalar types
//

/// The type of the floating-point numbers of 32 bits, which is the type of a
/// floating-point literal without a suffix.
///
public typealias Float = Float32;

/// The type of the floating-point numbers of 16 bits.
///
public typealias Half = Float16;

/// The type of the floating-point numbers of 64 bits.
///
public typealias Double = Float64;

//
// The names that the legacy language gives to the types above
//

public typealias bool = Bool;
public typealias int = Int;
public typealias uint = UInt;
public typealias half = Float16;
public typealias float = Float32;
public typealias double = Float64;
public typealias int8_t = Int8;
public typealias int16_t = Int16;
public typealias int32_t = Int32;
public typealias int64_t = Int64;
public typealias intptr_t = IntPtr;
public typealias uint8_t = UInt8;
public typealias uint16_t = UInt16;
public typealias uint32_t = UInt32;
public typealias uint64_t = UInt64;
public typealias uintptr_t = UIntPtr;
public typealias float16_t = Float16;
public typealias float32_t = Float32;
public typealias float64_t = Float64;

public typealias bool2 = Vector<Bool, 2>;
public typealias bool3 = Vector<Bool, 3>;
public typealias bool4 = Vector<Bool, 4>;
public typealias int2 = Vector<Int, 2>;
public typealias int3 = Vector<Int, 3>;
public typealias int4 = Vector<Int, 4>;
public typealias uint2 = Vector<UInt, 2>;
public typealias uint3 = Vector<UInt, 3>;
public typealias uint4 = Vector<UInt, 4>;
public typealias float2 = Vector<Float, 2>;
public typealias float3 = Vector<Float, 3>;
public typealias float4 = Vector<Float, 4>;

//
// The arithmetic operators
//
// The attribute `[KnownSemantics(...)]` names the operation that a function performs,
// for the front end, which computes the result of a call of such a function when the
// arguments of the call are constants.
//
// The front end relies on the following for a function with the attribute, and checks
// none of it:
//
// - The function is a function of this module. The attribute means nothing on a
//   function of another module.
// - The function has one type parameter, which is the type of each of its parameters
//   and of its result, and it has as many parameters as its operation has operands.
// - The function is called on no instance.
// - The argument of the attribute is the name of a known operation, which
//   `findKnownOperationOfFunction` lists. The front end evaluates no call of a function
//   whose attribute states another name.
//
// The front end evaluates a call of such a function only at the generic argument `Int`:
// no generic parameter takes a value of another scalar type yet.
//
// Without a space between an operator that ends with `<` and the `<` of its generic
// parameters, the lexer would read the two characters as one operator, so we write a
// space between them. We write one after each shift operator as well.
//

[KnownSemantics("add")]
public func +<T : __BuiltinArithmeticType>(left: T, right: T) -> T;
[KnownSemantics("subtract")]
public func -<T : __BuiltinArithmeticType>(left: T, right: T) -> T;
[KnownSemantics("multiply")]
public func *<T : __BuiltinArithmeticType>(left: T, right: T) -> T;
[KnownSemantics("divide")]
public func /<T : __BuiltinArithmeticType>(left: T, right: T) -> T;
[KnownSemantics("remainder")]
public func %<T : __BuiltinIntegerType>(left: T, right: T) -> T;
[KnownSemantics("negate")]
public prefix func -<T : __BuiltinArithmeticType>(value: T) -> T;

//
// The bitwise operators
//
// A shift takes the number of bits as a value of the type that it shifts. The front end
// evaluates no call of a bitwise operator yet, so none of them states the attribute
// `[KnownSemantics(...)]`.
//

public func &<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func |<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func ^<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func << <T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func >> <T : __BuiltinIntegerType>(left: T, right: T) -> T;
public prefix func ~<T : __BuiltinIntegerType>(value: T) -> T;

//
// The comparison operators
//

public func ==<T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;
public func !=<T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;
public func < <T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;
public func <=<T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;
public func ><T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;
public func >=<T : __BuiltinArithmeticType>(left: T, right: T) -> Bool;

public func ==(left: Bool, right: Bool) -> Bool;
public func !=(left: Bool, right: Bool) -> Bool;

//
// The compound assignment operators
//
// Each of them changes the value that the place of its first operand holds.
//

public func +=<T : __BuiltinArithmeticType>(left: inout T, right: T);
public func -=<T : __BuiltinArithmeticType>(left: inout T, right: T);
public func *=<T : __BuiltinArithmeticType>(left: inout T, right: T);
public func /=<T : __BuiltinArithmeticType>(left: inout T, right: T);
public func %=<T : __BuiltinIntegerType>(left: inout T, right: T);
public func &=<T : __BuiltinIntegerType>(left: inout T, right: T);
public func |=<T : __BuiltinIntegerType>(left: inout T, right: T);
public func ^=<T : __BuiltinIntegerType>(left: inout T, right: T);
public func <<=<T : __BuiltinIntegerType>(left: inout T, right: T);
public func >>=<T : __BuiltinIntegerType>(left: inout T, right: T);

//
// The increment and decrement operators
//
// Each of them changes the number that the place of its operand holds by one. The value
// of an operator before its operand is the number after the change, and the value of an
// operator after its operand is the number before it. A statement can drop that value,
// as the attribute `[DiscardableResult]` says.
//

[DiscardableResult]
public prefix func ++<T : __BuiltinArithmeticType>(value: inout T) -> T;
[DiscardableResult]
public prefix func --<T : __BuiltinArithmeticType>(value: inout T) -> T;
[DiscardableResult]
public postfix func ++<T : __BuiltinArithmeticType>(value: inout T) -> T;
[DiscardableResult]
public postfix func --<T : __BuiltinArithmeticType>(value: inout T) -> T;

)slang"
    R"slang(
//
// The operators of vectors
//
// An operator works on the elements of its operands, position by position. Where one
// operand is a vector and the other has the type of its elements, the operator works on
// each element of the vector and that other operand. The value of an arithmetic
// operator is the vector of the results, and a comparison of two vectors gives the
// vector of the truth values of the comparisons of their elements. A compound
// assignment changes the vector that the place of its first operand holds, and has no
// value.
//
// Each operator is generic in the type of the elements, which is a scalar type that has
// the operator, and in the element count.
//
// The module declares the following operators of vectors, and no other one yet:
//
// - The arithmetic operators, for two vectors, and for a vector and a value of the
//   element type in either order
// - The unary `-`
// - The comparisons of two vectors
// - The arithmetic compound assignments, whose second operand is a vector or a value of
//   the element type
//

public func +<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<T, N>;
public func +<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: T) -> Vector<T, N>;
public func +<T : __BuiltinArithmeticType, let N : Int>(left: T, right: Vector<T, N>) -> Vector<T, N>;
public func -<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<T, N>;
public func -<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: T) -> Vector<T, N>;
public func -<T : __BuiltinArithmeticType, let N : Int>(left: T, right: Vector<T, N>) -> Vector<T, N>;
public func *<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<T, N>;
public func *<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: T) -> Vector<T, N>;
public func *<T : __BuiltinArithmeticType, let N : Int>(left: T, right: Vector<T, N>) -> Vector<T, N>;
public func /<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<T, N>;
public func /<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: T) -> Vector<T, N>;
public func /<T : __BuiltinArithmeticType, let N : Int>(left: T, right: Vector<T, N>) -> Vector<T, N>;
public func %<T : __BuiltinIntegerType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<T, N>;
public func %<T : __BuiltinIntegerType, let N : Int>(left: Vector<T, N>, right: T) -> Vector<T, N>;
public func %<T : __BuiltinIntegerType, let N : Int>(left: T, right: Vector<T, N>) -> Vector<T, N>;
public prefix func -<T : __BuiltinArithmeticType, let N : Int>(value: Vector<T, N>) -> Vector<T, N>;

public func ==<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;
public func !=<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;
public func < <T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;
public func <=<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;
public func ><T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;
public func >=<T : __BuiltinArithmeticType, let N : Int>(left: Vector<T, N>, right: Vector<T, N>) -> Vector<Bool, N>;

public func +=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: Vector<T, N>);
public func +=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: T);
public func -=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: Vector<T, N>);
public func -=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: T);
public func *=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: Vector<T, N>);
public func *=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: T);
public func /=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: Vector<T, N>);
public func /=<T : __BuiltinArithmeticType, let N : Int>(left: inout Vector<T, N>, right: T);
public func %=<T : __BuiltinIntegerType, let N : Int>(left: inout Vector<T, N>, right: Vector<T, N>);
public func %=<T : __BuiltinIntegerType, let N : Int>(left: inout Vector<T, N>, right: T);

//
// The logical operators
//

public prefix func !(value: Bool) -> Bool;
)slang";

} // namespace

UnownedStringSlice getTextOfCoreModule()
{
    return UnownedStringSlice(kTextOfCoreModule);
}

} // namespace SlangRemastered
