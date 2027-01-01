#language slang remastered
module vectorOperations;

// This test shows the IR of a call whose callee is a vector type, and of the operators
// of vectors.

// A call of a vector type becomes a `makeVector` of its arguments, in which an argument
// that is a vector stands for its elements. A call with one argument that is no vector
// becomes a `MakeVectorFromScalar`.

func create(v : float3, s : Float) -> float4
{
    let a = float3(1.0, 2.0, 3.0);
    let b = float3(s);
    let c = float4(v, 1.0);
    let d = float4(v.xy, v.zz);
    let e = int2(1, 2);
    return c + d + float4(a + b, Float(e.x));
}

// An operator of two vectors becomes the instruction of its operation on the two
// vectors. Where one operand is a vector and the other has the type of its elements,
// a `MakeVectorFromScalar` makes a vector of the other operand first. A comparison
// gives a vector of truth values.

func combine(a : float3, b : float3, i : int2, u : uint2) -> float3
{
    let c = a + b * a - a / 2.0;
    let d = 2.0 * c;
    let e = -d;
    var m = e;
    m += b;
    m *= 2.0;
    let less = a < b;
    let remainders = i % 2;
    let sums = u + u;
    return m;
}
