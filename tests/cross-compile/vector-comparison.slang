// vector-comparison.slang

//TEST:SIMPLE(filecheck=CHECK):-target spirv-assembly -entry main -stage fragment -Wno-use-of-non-short-circuiting-operator

// This test ensures that we cross-compile vector comparison operators
// correctly to GLSL

// CHECK: OpFOrdEqual %v4bool
// CHECK: OpFOrdLessThan %v4bool
// CHECK: OpFOrdGreaterThan %v4bool
// CHECK: OpFOrdLessThanEqual %v4bool
// CHECK: OpFOrdGreaterThanEqual %v4bool
// CHECK: OpFUnordNotEqual %v4bool

struct Param
{
    var a : float4; var b : float4;
}
param params : ParameterBlock<Param>;
[shader("fragment")]
entry_point main([SystemValue("Target")] entryPointResult : out float4)
{
    var v0 : float4 = params.a;
    var v1 : float4 = params.b;
    var result : float4 = v0 == v1 ? float4(2.0f) : float4(3.0f);
    result += v0 < v1 ? float4(2.0f) : float4(3.0f);
    result += v0 > v1 ? float4(2.0f) : float4(3.0f);
    result += v0 <= v1 ? float4(2.0f) : float4(3.0f);
    result += v0 >= v1 ? float4(2.0f) : float4(3.0f);
    result += v0 != v1 ? float4(2.0f) : float4(3.0f);
    { entryPointResult = result; return; }
}