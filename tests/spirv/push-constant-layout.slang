//TEST:SIMPLE(filecheck=CHECK): -target spirv -fvk-use-entrypoint-name
// CHECK-NOT: std140
struct Transform
{
    var Tint : float4;
    var ScaleRot : float2x2;
    var Translation : float2;
}

[vk.push_constant]
param transform1 : ConstantBuffer<Transform>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain1()
{
    outputBuffer[0] = transform1.Translation.x;
}

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain2(
    [vk.push_constant] transform2 : ConstantBuffer<Transform>)
{
    outputBuffer[0] = transform2.Translation.x;
}