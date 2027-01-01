//TEST:REFLECTION(filecheck=REFLECTION): -target spirv-asm -entry main -stage compute

// REFLECTION: "bindlessSpaceIndex": 0

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point main(
    [vk.binding(3, 2)]
    input : StructuredBuffer<float>,
    [vk.binding(4, 2)]
    output : RWStructuredBuffer<float>,
    [SystemValue("DispatchThreadID")] tid : uint3)
{
    var texture : Texture2D<float4> = DescriptorHandle<Texture2D<float4>>(uint2(tid.x, 0));
    output[tid.x] = input[tid.x] + texture.Load(int3(0, 0, 0)).x;
}
