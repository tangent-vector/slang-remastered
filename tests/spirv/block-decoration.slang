//TEST:SIMPLE(filecheck=CHECK): -target spirv

// Check that we don't produce duplicate `Block` decorations.

// CHECK: OpDecorate %RWStructuredBuffer Block
// CHECK-NOT: OpDecorate %RWStructuredBuffer Block

struct Particle {
    var _m0 : float4;
}

[vk.binding(0)]
param particleOut : RWStructuredBuffer<Particle>;

[shader("fragment")]
entry_point main([SystemValue("TARGET")] result : out float4) {
    { result = particleOut[0]._m0; return; }
}