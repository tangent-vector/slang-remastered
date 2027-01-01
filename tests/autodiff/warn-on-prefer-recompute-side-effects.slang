//TEST:SIMPLE(filecheck=CHECK): -target spirv -line-directive-mode none

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Group var s_shared : float;

[BackwardDifferentiable]
[PreferRecompute]
func get_thread_5_value(v : float, group_thread_id : uint) -> float
{
    if(group_thread_id == 5)
    {
        s_shared = detach(v);
        // CHECK: warning[E42050]: [PreferRecompute] on function with side effects
        // CHECK: get_thread_5_value has [PreferRecompute] and may have side effects. side effects may execute multiple times. use [PreferRecompute(SideEffectBehavior.Allow)], or mark function with [__NoSideEffect]
    }
    GroupMemoryBarrierWithGroupSync();
    return s_shared;
}

[BackwardDifferentiable]
[PreferRecompute(SideEffectBehavior.Allow)] // Suppress warning here
func get_thread_6_value(v : float, group_thread_id : uint) -> float
{
    if (group_thread_id == 6)
    {
        s_shared = detach(v);
        // CHECK-NOT: warning[E42050]

    }
    GroupMemoryBarrierWithGroupSync();
    return s_shared;
}

[shader("compute")]
[numthreads(128, 1, 1)]
entry_point computeMain([SystemValue("GroupThreadID")] group_thread_id : uint3, [SystemValue("DispatchThreadID")] dispatch_thread_id : uint3)
{
    var value : DifferentialPair<float> = diffPair(3.0f, 0.0f);

    bwd_diff(get_thread_5_value)(value, group_thread_id.x, 1.0f);
    bwd_diff(get_thread_6_value)(value, group_thread_id.x, 1.0f);

    outputBuffer[dispatch_thread_id.x] = value.d;
}
