// slang-remastered-core-module.cpp
#include "slang-remastered/front-end/checker/slang-remastered-module.h"

//
// This file holds the text of the core module, as a string literal. The text is
// written in the language that the front end implements, and `checkModule` checks it
// like the text of any other module.
//

namespace SlangRemastered
{

namespace
{

const char kTextOfCoreModule[] = R"slang(#language slang remastered
module core;

/// The type of the truth values `true` and `false`.
///
public struct Bool {}

/// The type of the signed integers of 32 bits.
///
public struct Int {}

/// The type of the floating-point numbers of 32 bits.
///
public struct Float {}

/// The type of the arrays of `N` elements of the type `T`, which is also written
/// `T[N]`.
///
public struct Array<T, let N : Int> {}

//
// The names that the legacy language gives to the scalar types above
//

public typealias bool = Bool;
public typealias int = Int;
public typealias float = Float;

//
// The arithmetic operators
//
// The attribute `[KnownSemantics(...)]` names the operation that a function performs,
// for the front end, which computes the result of a call of such a function when the
// arguments of the call are constants.
//

[KnownSemantics("add")]
public func +(left: Int, right: Int) -> Int;
[KnownSemantics("subtract")]
public func -(left: Int, right: Int) -> Int;
[KnownSemantics("multiply")]
public func *(left: Int, right: Int) -> Int;
[KnownSemantics("divide")]
public func /(left: Int, right: Int) -> Int;
[KnownSemantics("remainder")]
public func %(left: Int, right: Int) -> Int;
[KnownSemantics("negate")]
public prefix func -(value: Int) -> Int;

public func +(left: Float, right: Float) -> Float;
public func -(left: Float, right: Float) -> Float;
public func *(left: Float, right: Float) -> Float;
public func /(left: Float, right: Float) -> Float;
public prefix func -(value: Float) -> Float;

//
// The comparison operators
//
// A `<` that no space follows is an angle bracket to the lexer, so we write a space
// between the operator `<` and the `(` of its parameters.
//

public func ==(left: Int, right: Int) -> Bool;
public func !=(left: Int, right: Int) -> Bool;
public func < (left: Int, right: Int) -> Bool;
public func <=(left: Int, right: Int) -> Bool;
public func >(left: Int, right: Int) -> Bool;
public func >=(left: Int, right: Int) -> Bool;

public func ==(left: Float, right: Float) -> Bool;
public func !=(left: Float, right: Float) -> Bool;
public func < (left: Float, right: Float) -> Bool;
public func <=(left: Float, right: Float) -> Bool;
public func >(left: Float, right: Float) -> Bool;
public func >=(left: Float, right: Float) -> Bool;

public func ==(left: Bool, right: Bool) -> Bool;
public func !=(left: Bool, right: Bool) -> Bool;

//
// The compound assignment operators
//
// Each of them changes the value that the place of its first operand holds.
//

public func +=(left: inout Int, right: Int);
public func -=(left: inout Int, right: Int);
public func *=(left: inout Int, right: Int);
public func /=(left: inout Int, right: Int);
public func %=(left: inout Int, right: Int);

public func +=(left: inout Float, right: Float);
public func -=(left: inout Float, right: Float);
public func *=(left: inout Float, right: Float);
public func /=(left: inout Float, right: Float);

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
