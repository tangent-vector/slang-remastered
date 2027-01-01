// Pin the lowered codegen shape of fast-pathed builtin operators in (non-GLSL) HLSL
// semantics:
//  - `vector * scalar` uses the SPIR-V OpVectorTimesScalar simplification (the operands stay
//    mixed vector/scalar through lowering rather than being splat + component-wise multiplied).
//  - `matrix * matrix` is a *component-wise* multiply, NOT an algebraic matrix product, so no
//    OpMatrixTimesMatrix is emitted (that is the GLSL-only semantics, which the fast path
//    bails on).

//TEST:SIMPLE(filecheck=VTS):-target spirv -entry computeMain -stage compute
//TEST:SIMPLE(filecheck=NOMATMUL):-target spirv -entry computeMain -stage compute

//TEST_INPUT: set o = out ubuffer(data=[0 0 0 0], stride=4)
param o : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] d : uint3)
{
    var v : float3 = float3(d);
    var s : float = float(d.x);
    var vs : float3 = v * s; // vector * scalar

    var a : float2x2 = float2x2(v.x, v.y, v.z, s);
    var b : float2x2 = float2x2(s, v.z, v.y, v.x);
    var m : float2x2 = a * b; // component-wise multiply (HLSL), not a matrix product

    o[0] = vs.x + m[0][0] + m[1][1];

    // VTS: OpVectorTimesScalar
    // NOMATMUL-NOT: OpMatrixTimesMatrix
}
