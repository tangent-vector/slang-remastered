//TEST:SIMPLE(filecheck=SPIRV): -entry computeMain -stage compute -target spirv
//TEST:SIMPLE(filecheck=HLSL): -entry computeMain -stage compute -target spirv
//TEST:SIMPLE(filecheck=GLSL): -entry computeMain -stage compute -target spirv

// SPIRV: OpEntryPoint
// GLSL: main
// HLSL: computeMain


[vk.binding(0, 0)] param addresses : ConstantBuffer<uint64_t[1000]>;
param buffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3, [SystemValue("GroupIndex")] groupIndex : uint)
{
    printf("\nfrom gpu: %llu", addresses[0]);
}