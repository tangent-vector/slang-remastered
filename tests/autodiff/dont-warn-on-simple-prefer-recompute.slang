//TEST:SIMPLE(filecheck=CHECK): -target spirv -line-directive-mode none -stage compute -entry computeMain
//TEST:SIMPLE(filecheck=CHECK): -target spirv -line-directive-mode none

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[BackwardDifferentiable]
[PreferRecompute]
func comp(a : float, b : float) -> float
{
    // CHECK: standard error = {
    // CHECK-NEXT: }
    return a * b;
}


[shader("compute")]
[numthreads(128, 1, 1)]
entry_point computeMain([SystemValue("GroupThreadID")] group_thread_id : uint3, [SystemValue("DispatchThreadID")] dispatch_thread_id : uint3)
{
    var value1 : DifferentialPair<float> = diffPair(3.0f, 0.0f);
    var value2 : DifferentialPair<float> = diffPair(3.0f, 0.0f);

    bwd_diff(comp)(value1, value2, 1.0f);

    outputBuffer[dispatch_thread_id.x] = value1.d;
}