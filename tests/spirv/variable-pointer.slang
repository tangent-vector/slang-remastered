//TEST:SIMPLE(filecheck=SPIRV): -target spirv

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Check that a buffer chosen in a branch is read correctly per thread.
// SPIRV-NOT: VariablePointers
// SPIRV: OpEntryPoint

//TEST_INPUT:set buffer1 = ubuffer(data=[1.0], stride=4)
param buffer1 : StructuredBuffer<float>;
//TEST_INPUT:set buffer2 = ubuffer(data=[2.0], stride=4)
param buffer2 : StructuredBuffer<float>;
//TEST_INPUT:set output = out ubuffer(data=[0.0 0.0], stride=4)
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(2,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    var buffer : StructuredBuffer<float>;
    if (id == 0)
        buffer = buffer1;
    else
        buffer = buffer2;
    output[id] = buffer[0];
    // CHECK: 1.0
    // CHECK: 2.0
}