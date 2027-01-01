//TEST:SIMPLE(filecheck=CHECK): -target spirv -profile glsl_460

struct WorkData {
    var A : float[2048 * 2048];
    var B : float[2048 * 2048];
}
struct PushData {
    var Input : WorkData*;
    var Dest : float*;
}

[vk.push_constant] param cb : ConstantBuffer<PushData>;

// CHECK: OpEntryPoint

[shader("compute")]
[numthreads(64, 1, 1)]
entry_point ComputeMain([SystemValue("DispatchThreadID")] tid : uint)
{
    cb.Dest[tid] = cb.Input->A[tid] * cb.Input->B[tid];
}