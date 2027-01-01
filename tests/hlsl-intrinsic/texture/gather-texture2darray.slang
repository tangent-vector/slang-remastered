// gather-texture2darray.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry main -stage compute
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry main -stage compute

// Test gathering from a `Texture2DArray`

param t : Texture2DArray<uint>;
param t1 : Texture2DArray<float4>;
param s : SamplerState;
param b : RWBuffer<uint4>;

[shader("compute")]
[numthreads(32, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    // DXIL: @dx.op.textureGather.i32
    // DXIL: @dx.op.textureGather.f32

    // SPIRV: OpImageGather
    // SPIRV: OpImageGather

    b[tid.x] = t.Gather(s, tid);

    b[tid.x] += uint4(t1.Gather(s, tid));
}
