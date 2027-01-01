//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv -line-directive-mode none

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

@Group var s_shared : float;

[BackwardDifferentiable]
func get_thread_5_value(v : float, group_thread_id : uint) -> float
{
    if(group_thread_id == 5)
    {
        // Using 'detach(v)' makes the error go away
        s_shared = v;
        // CHECK: error[E41031]: derivative is lost during assignment
        // CHECK: derivative is lost during assignment to non-differentiable location, use 'detach()' to clarify intention.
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

    outputBuffer[dispatch_thread_id.x] = value.d;
}
