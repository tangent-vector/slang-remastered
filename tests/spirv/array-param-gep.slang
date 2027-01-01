//TEST:SIMPLE(filecheck=CHECK): -target spirv -entry computeMain -stage compute

// Check that we are not generating spirv that loads a global resource array into a SSA register,
// instead, these arrays should always be accessed via direct OpAccessChain operations to avoid
// creating a lot of local load/stores in the driver compiler.

struct Scene
{
    var samplers : SamplerState[256];
    var textures : Texture2D[100];
}

param scene : ParameterBlock<Scene>;
struct Material
{
    var sampler : int;
    var texture : int;
}

param result : RWStructuredBuffer<float4>;

func shade(scene : Scene, mat : Material) -> float4
{
    return scene.textures[mat.texture].SampleLevel(scene.samplers[mat.sampler], float2(0,0), 0);
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain(@Uniform mat : Material)
{
    // CHECK: OpEntryPoint
    // CHECK-NOT: OpLoad {{.*}} %scene{{.*}}samplers
    // CHECK-NOT: OpLoad {{.*}} %scene{{.*}}textures
    result[0] = shade(scene, mat);
}