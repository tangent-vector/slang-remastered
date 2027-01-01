
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-profile sm_6_1
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'WaveActiveSum'
// TODO: Remove `no-downstream-validation` when DXC accepts the output. `-capability sm_6_1` does not change the profile, so `slangc` validates with FXC, and FXC rejects `WaveActiveSum`.
// TODO: Remove `no-downstream-validation` when FXC accepts the output. FXC: error X3004: undeclared identifier 'WaveActiveSum'

//CHECK-NOT: warning[E41012]
//CHECK_WARN: warning[E41012]
//CHECK: computeMain

//TEST_INPUT:ubuffer(data=[1], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // BUF: 1
    outputBuffer[0] = WaveActiveSum(1);
}
