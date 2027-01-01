// SampleGrad of a half-typed texture on the CUDA target must be rejected with a
// source-level error (E41400): the CUDA `tex*Grad<T>` built-ins have no __half
// overload, so a half texel would otherwise emit CUDA that NVRTC cannot compile.
// float/uint/int textures must still emit a `tex*Grad<...>` call, and a generic
// float SampleGrad wrapper must compile with no diagnostic.


// Supported texel types emit a clean call, with no diagnostic.

// A generic float SampleGrad wrapper must compile with no diagnostic at all (an
// exhaustive `diag` test with no annotations passes iff zero diagnostics are
// emitted), so the guard does not fire for a symbolic T.
//TEST:SIMPLE(diag=GEN,exit-code=0): -target spirv -entry eGenericFloat -stage compute

param gHalf : Sampler2D<half>;
param gHalf4 : Sampler2D<half4>;
param gHalf4_3D : Sampler3D<half4>;
param gHalf4_2DArr : Sampler2DArray<half4>;
param gFloat4 : Sampler2D<float4>;
param gUint4 : Sampler2D<uint4>;
param gInt4 : Sampler2D<int4>;
param gFloat4_2DArr : Sampler2DArray<float4>;

param outBuf : RWStructuredBuffer<float>;

//H1: error[E41400]: static assertion failed
//H1: 'SampleGrad' of a half-typed texture is not supported for the 'cuda' target
[shader("compute")][numthreads(1, 1, 1)]
entry_point eHalf() { outBuf[0] = gHalf.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)); }

//H4: error[E41400]: static assertion failed
//H4: 'SampleGrad' of a half-typed texture is not supported for the 'cuda' target
[shader("compute")][numthreads(1, 1, 1)]
entry_point eHalf4() { outBuf[0] = gHalf4.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x; }

//H3D: error[E41400]: static assertion failed
//H3D: 'SampleGrad' of a half-typed texture is not supported for the 'cuda' target
[shader("compute")][numthreads(1, 1, 1)]
entry_point eHalf4_3D() { outBuf[0] = gHalf4_3D.SampleGrad(float3(0.5f), float3(0.01f, 0.0f, 0.0f), float3(0.0f, 0.01f, 0.0f)).x; }

// The guard sits above the shape switch, so the layered (array) arm is rejected too.
//H2DA: error[E41400]: static assertion failed
//H2DA: 'SampleGrad' of a half-typed texture is not supported for the 'cuda' target
[shader("compute")][numthreads(1, 1, 1)]
entry_point eHalf4_2DArr() { outBuf[0] = gHalf4_2DArr.SampleGrad(float3(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x; }

//FLOAT: tex2DGrad<float4
[shader("compute")][numthreads(1, 1, 1)]
entry_point eFloat() { outBuf[0] = gFloat4.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x; }

//UINT: tex2DGrad<uint4
[shader("compute")][numthreads(1, 1, 1)]
entry_point eUint() { outBuf[0] = float(gUint4.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x); }

//INT: tex2DGrad<int4
[shader("compute")][numthreads(1, 1, 1)]
entry_point eInt() { outBuf[0] = float(gInt4.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x); }

//FLOAT2DA: tex2DLayeredGrad<float4
[shader("compute")][numthreads(1, 1, 1)]
entry_point eFloat4_2DArr() { outBuf[0] = gFloat4_2DArr.SampleGrad(float3(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f)).x; }

// The guard is a `static_assert(!__isHalf<T>())` over a type predicate, which folds to a
// concrete bool per specialization, so it must not fire while the generic body is checked.
func sampleGradR<T : ITexelElement>(t : Sampler2D<T>) -> T
{
    return t.SampleGrad(float2(0.5f), float2(0.01f, 0.0f), float2(0.0f, 0.01f));
}
//GENERIC: tex2DGrad<float4
[shader("compute")][numthreads(1, 1, 1)]
entry_point eGenericFloat() { outBuf[0] = sampleGradR<float4>(gFloat4).x; }
