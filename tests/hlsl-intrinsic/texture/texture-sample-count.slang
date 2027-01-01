//TEST:SIMPLE(filecheck=DXIL): -target spirv -profile sm_6_6 -entry main -stage compute

// Test that Texture2DMS accepts an optional sampleCount argument
// and the argument correctly appears in the output hlsl.

// CHECK: Texture2DMS<uint > t_0 : register(t0);
// CHECK: Texture2DMS<uint, 4 > tExplicit_0 : register(t1);
// DXIL: main

param t : Texture2DMS<uint>;
param tExplicit : Texture2DMS<uint, 4>;

param s : SamplerState;
param b : RWBuffer<uint4>;

[shader("compute")]
[numthreads(32, 1, 1)]
entry_point main([SystemValue("DispatchThreadID")] tid : uint3)
{
    let v = t.Load(int2(0, 0), 1) + tExplicit.Load(int2(1,1),2);
    b[tid.x] = v;
}
