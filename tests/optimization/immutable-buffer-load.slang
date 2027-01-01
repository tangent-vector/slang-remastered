// Test that we can use ImmutablePtr<T> to result in more optimized buffer loads
// in SPIR-V and CUDA.

//TEST:SIMPLE(filecheck=SPV): -target spirv
param data : ImmutablePtr<float4>;

param result : float4*;

func work(ptr : ImmutablePtr<float4>) -> float4
{
    return *ptr;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // SPV: Restrict
    // PTX: ld.global.nc.v4.f32
    *result = work(data) + float4(1,2,3,4);
}