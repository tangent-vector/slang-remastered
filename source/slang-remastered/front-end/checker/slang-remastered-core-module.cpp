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
// Each operator of the scalar types of numbers is one generic function, whose type
// parameter takes each of those types that has the operator. An interface below names
// those types, as the constraint of such a parameter. Neither interface declares a
// member, because the compiler knows what each operator does for each of the types.
//
// The attribute `[sealed]` says that only a declaration of this module states a
// conformance to the interface, or states the interface as a base of another one.
//

/// The interface of the scalar types of numbers, which have the arithmetic operators
/// other than the remainder, and the comparisons.
///
[sealed]
public interface __BuiltinArithmeticType {}

/// The interface of the scalar types of integers, which have the remainder, the bitwise
/// operators and the shifts beside what its base gives every scalar type of numbers.
///
[sealed]
public interface __BuiltinIntegerType : __BuiltinArithmeticType {}

//
// The scalar types
//
// Each scalar type of numbers declares one generic constructor, which takes a value of
// each of those types, itself included. `Bool` conforms to neither interface, so the
// generic constructor takes no `Bool`, and each scalar type of numbers declares a
// second constructor that takes one. `Bool` declares the generic constructor. None of
// these constructors has a body, because each stands for a conversion that the compiler
// knows: a number from a `Bool` is 1 for `true` and 0 for `false`, and a `Bool` from a
// number is `true` for every number but zero.
//

/// The type of the truth values `true` and `false`.
///
public struct Bool
{
    init<T : __BuiltinArithmeticType>(value: T);
}

/// The type of the signed integers of 8 bits.
///
public struct Int8 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the signed integers of 16 bits.
///
public struct Int16 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the signed integers of 32 bits.
///
public struct Int32 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the signed integers of the width with which a target computes by
/// default. The width is at least that of `Int32` and at most that of `IntPtr`.
///
public struct Int : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the signed integers of the width of a pointer of the target.
///
public struct IntPtr : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the signed integers of 64 bits.
///
public struct Int64 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of 8 bits.
///
public struct UInt8 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of 16 bits.
///
public struct UInt16 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of 32 bits.
///
public struct UInt32 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of the width of `Int`.
///
public struct UInt : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of the width of a pointer of the target.
///
public struct UIntPtr : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the unsigned integers of 64 bits.
///
public struct UInt64 : __BuiltinIntegerType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the floating-point numbers of 16 bits.
///
public struct Float16 : __BuiltinArithmeticType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the floating-point numbers of 32 bits.
///
public struct Float32 : __BuiltinArithmeticType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
}

/// The type of the floating-point numbers of 64 bits.
///
public struct Float64 : __BuiltinArithmeticType
{
    init<T : __BuiltinArithmeticType>(value: T);
    init(value: Bool);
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

)slang"
    R"slang(
//
// The parameter group types
//
// A parameter group holds one value, its element, which a program reads. A member term
// or a subscript term whose base is a parameter group names a part of the element, and
// a parameter group stands where a value of the type of its element is expected. The
// compiler gives a parameter group that meaning, so the structs declare no member.
//

/// The type of the buffers that hold one value of the type `T`, which a program reads.
///
public struct ConstantBuffer<T> {}

/// The type of the groups of program parameters that hold one value of the type `T`,
/// which a program reads. A target that puts the parameters of a program into sets, as
/// Vulkan does with its descriptor sets, gives the value of such a group a set of its
/// own, where the value of a `ConstantBuffer<T>` is in the set of the parameters around
/// it.
///
public struct ParameterBlock<T> {}

//
// The byte address buffer types
//
// A byte address buffer is a buffer of bytes. A program reads a value of a type that it
// chooses at a location of the buffer, and writes one there when the buffer allows it.
// The *location* is the number of bytes from the start of the buffer to the first byte
// of the value, and it must be a multiple of 4 in every call. A buffer addresses its
// bytes by a `UInt`, so a function takes a location of another integer type as
// `UInt(location)` converts it.
//
// A call can promise more about its location than a multiple of 4, which lets the
// compiler read or write more bytes at once. A call of `LoadAligned` or of
// `StoreAligned` without an alignment promises a multiple of the *natural alignment* of
// the type of the value: the largest power of two that divides the number of bytes from
// one value of the type to the next in an array. That is 8 for a vector of two `UInt`,
// 4 for a vector of three, and 16 for a vector of four. A call that states an
// `alignment` promises a multiple of that number of bytes instead, and the compiler
// requires the following of an `alignment`:
//
// - It is a constant, and the compiler supports only an integer literal there yet.
// - It is zero, which promises nothing, or a power of two that is no less than the
//   alignment that the scalar values inside a value of the type need.
//
// Each function of the two structs stands for an instruction of the IR, so none has a
// body. The compiler knows the functions by their names and by the number of their
// parameters, and requires the following of each:
//
// - A function that loads takes a location, and then an alignment when it has a second
//   parameter, and returns the value at the location.
// - A function that stores takes a location, then the value to write there, and then an
//   alignment when it has a third parameter.
//
// The function `Load` without generic parameters is declared for a location of the type
// `Int` and for one of the type `UInt`, and not for every integer type. With a generic
// parameter for the type of its location, the `UInt` of the call `b.Load<UInt>(0)`
// could be the type of that location, so the call could mean that function as well as
// the `Load` whose first generic parameter is the type of its value.
//

/// The type of the buffers of bytes that a program reads. The struct declares no
/// function that stores.
///
public struct ByteAddressBuffer
{
    /// Load the `UInt` at `location`, which has the type `Int`.
    ///
    public func Load(location: Int) -> UInt;

    /// Load the `UInt` at `location`, which has the type `UInt`.
    ///
    public func Load(location: UInt) -> UInt;

    /// Load the vector of two `UInt` at `location`.
    ///
    public func Load2<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 2>;

    /// Load the vector of three `UInt` at `location`.
    ///
    public func Load3<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 3>;

    /// Load the vector of four `UInt` at `location`.
    ///
    public func Load4<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 4>;

    /// Load the value of the type `T` at `location`.
    ///
    public func Load<T, L : __BuiltinIntegerType>(location: L) -> T;

    /// Load the value of the type `T` at `location`, which the call promises to be a
    /// multiple of the natural alignment of `T`.
    ///
    public func LoadAligned<T, L : __BuiltinIntegerType>(location: L) -> T;

    /// Load the value of the type `T` at `location`, which the call promises to be a
    /// multiple of `alignment`.
    ///
    public func LoadAligned<T, L : __BuiltinIntegerType>(location: L, alignment: UInt) -> T;
}

/// The type of the buffers of bytes that a program reads and writes.
///
public struct RWByteAddressBuffer
{
    /// Load the `UInt` at `location`, which has the type `Int`.
    ///
    public func Load(location: Int) -> UInt;

    /// Load the `UInt` at `location`, which has the type `UInt`.
    ///
    public func Load(location: UInt) -> UInt;

    /// Load the vector of two `UInt` at `location`.
    ///
    public func Load2<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 2>;

    /// Load the vector of three `UInt` at `location`.
    ///
    public func Load3<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 3>;

    /// Load the vector of four `UInt` at `location`.
    ///
    public func Load4<L : __BuiltinIntegerType>(location: L) -> Vector<UInt, 4>;

    /// Load the value of the type `T` at `location`.
    ///
    public func Load<T, L : __BuiltinIntegerType>(location: L) -> T;

    /// Load the value of the type `T` at `location`, which the call promises to be a
    /// multiple of the natural alignment of `T`.
    ///
    public func LoadAligned<T, L : __BuiltinIntegerType>(location: L) -> T;

    /// Load the value of the type `T` at `location`, which the call promises to be a
    /// multiple of `alignment`.
    ///
    public func LoadAligned<T, L : __BuiltinIntegerType>(location: L, alignment: UInt) -> T;

    /// Store `value` at `location`.
    ///
    public func Store<T, L : __BuiltinIntegerType>(location: L, value: T);

    /// Store `value` at `location`, which the call promises to be a multiple of
    /// `alignment`.
    ///
    public func Store<T, L : __BuiltinIntegerType>(location: L, value: T, alignment: UInt);

    /// Store `value` at `location`, which the call promises to be a multiple of the
    /// natural alignment of `T`.
    ///
    public func StoreAligned<T, L : __BuiltinIntegerType>(location: L, value: T);
}

//
// Other names of the scalar types
//

/// The type of the floating-point numbers of 32 bits, which a floating-point literal
/// without a suffix has when nothing expects another type of it.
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
// The operators
//
// The name of an operator function is the token of the operator. Without a space
// between a name that ends with `<` and the `<` of the generic parameters, the lexer
// would read the two as one token, so the declarations of `<` and of `<<` have a space
// there.
//

//
// The arithmetic operators
//
// The attribute `[KnownSemantics(...)]` names the operation that a function performs,
// for the front end, which computes the result of a call of such a function when the
// arguments of the call are constants.
//
// The front end reads the attribute on a function of this module alone: it means
// nothing on a function of another module. The front end relies on the following for a
// function with the attribute, and checks none of it:
//
// - The function has one type parameter, which is the type of each of its parameters
//   and of its result, and it has as many parameters as its operation has operands.
// - The function is called on no instance.
// - The argument of the attribute is the name of a known operation, which
//   `findKnownOperationOfFunction` lists. The front end evaluates no call of a function
//   whose attribute states another name.
//
// The front end evaluates a call of such a function only at the generic argument `Int`.
// No generic parameter takes a value of another scalar type yet, but the label of a
// `case` can have another integer type, and the front end reports a call in such a
// label as not supported.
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
// A shift takes the number of bits as a value of any integer type, and its value has
// the type of the number that it shifts. The front end evaluates no call of a bitwise
// operator yet, so none of them states the attribute `[KnownSemantics(...)]`.
//

public func &<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func |<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func ^<T : __BuiltinIntegerType>(left: T, right: T) -> T;
public func << <L : __BuiltinIntegerType, R : __BuiltinIntegerType>(left: L, right: R) -> L;
public func >><L : __BuiltinIntegerType, R : __BuiltinIntegerType>(left: L, right: R) -> L;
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

// `Bool` is no type of numbers, so it conforms to neither interface, and its two
// comparisons are functions of their own.
//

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
public func <<=<L : __BuiltinIntegerType, R : __BuiltinIntegerType>(left: inout L, right: R);
public func >>=<L : __BuiltinIntegerType, R : __BuiltinIntegerType>(left: inout L, right: R);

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
