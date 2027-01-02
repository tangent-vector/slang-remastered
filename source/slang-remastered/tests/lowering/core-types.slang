// core-types.slang

//
// The core module declares types that the IR has a type of its own for: the scalar
// types, the generic structs `Array`, `Vector`, `RWStructuredBuffer`,
// `StructuredBuffer`, `ConstantBuffer` and `ParameterBlock`, and the two byte address
// buffer types. This test lowers the scalar types, vectors and structured buffers, the
// terms that denote the elements of a vector and of a structured buffer, and the
// conversions between scalar types. The tests `arrays.slang`, `parameter-groups.slang`
// and `byte-address-buffers.slang` lower the other types.
//

//
// A program parameter is a global parameter of the IR. A structured buffer type of the
// IR states the element type and the layout of the elements, which is the default
// layout.
//

param output : RWStructuredBuffer<Float>;
param input : StructuredBuffer<Int>;

//
// One letter after a vector names one element, which the IR gets with `getElement`
// from a vector that is a value, and with `getElementPtr` from one that is a place.
// Several letters name a vector of those elements, which is a `swizzle` instruction.
//

func reversed(v: Vector<Float, 3>) -> Vector<Float, 3>
{
    return v.zyx;
}

func withFirstElement(v: Vector<Float, 3>, first: Float) -> Vector<Float, 3>
{
    var result = v;
    result.x = first;
    result[1] = v.z;
    return result;
}

func firstTwo(v: Vector<Int, 4>) -> Vector<Int, 2>
{
    return v.rg;
}

//
// An element of an `RWStructuredBuffer` is a place, whose address the IR gets with
// `rwstructuredBufferGetElementPtr`. An element of a `StructuredBuffer` is a value,
// which the IR loads with `structuredBufferLoad`.
//

func copyElement(index: UInt)
{
    output[index] = Float(input[index]);
}

func addToElement(index: Int, amount: Float)
{
    output[index] += amount;
}

//
// A constructor of a scalar type that takes a value of another scalar type is a cast
// in the IR, and the operators of `UInt` lower to the same operations of the IR as the
// operators of `Int`.
//

func convert(i: UInt, k: Int, x: Float) -> Float
{
    let a = Int(i);
    let b = UInt(k);
    let c = UInt(x);
    let d = i * 2 + b;
    return Float(a) + Float(c) + Float(d);
}

func isSmall(i: UInt) -> Bool
{
    return i < 4;
}

//
// A constructor of a scalar type of numbers that takes a `Bool`, and the constructor of
// `Bool` that takes a number, are casts in the IR as well.
//

func countTruthValues(flag: Bool, x: Float) -> Int
{
    let isNonzero = Bool(x);
    return Int(flag) + Int(isNonzero);
}
