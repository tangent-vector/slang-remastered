//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpImageSampleDrefExplicitLod
// CHECK: OpImageSampleDrefExplicitLod

param ss : Sampler2DShadow;

param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    output[0] = ss.SampleCmpLevelZero(float2(0.0), 0.5);

    var level : float = 1.5;
    output[1] = ss.SampleCmpLevel(float2(0.0), 0.5, level);
}
