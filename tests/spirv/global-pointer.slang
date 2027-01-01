//TEST:SIMPLE(filecheck=CHECK): -target spirv

// CHECK: OpDecorate %g_Instance AliasedPointer

@Strand var g_Instance : int* = nullptr;

[vk.push_constant] param dest : int*;

[shader("compute")]
[numthreads(1)]
entry_point ComputeMain([SystemValue("DispatchThreadID")] tid : int) {
    // int* g_Instance = nullptr;
    if (tid % 2 == 0) g_Instance = dest;
    if (g_Instance) g_Instance[tid] = 123;
}