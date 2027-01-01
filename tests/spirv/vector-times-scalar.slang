
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type
//TEST:SIMPLE(filecheck=CHECK): -target spirv -stage compute -entry computeMain

//TEST_INPUT:set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : RWStructuredBuffer<float>;

// Test that we are able to use the VectorTimesScalar opcode to simplify the resulting spirv.

// CHECK: OpVectorTimesScalar

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int3)
{
    var v : float3 = tid + 2.0;
    var v1 : float3 = v * 0.5;
    // BUFFER: 1.0
    output[0] = v1.x;
}