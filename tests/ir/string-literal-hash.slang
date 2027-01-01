//TEST:COMPARE_COMPUTE(targets=all):

// Note: disabled on CPU target until we can fill
// in a more correct/complete `String` and `getStringHash`
// for that target.
//


import string_literal_module;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
    [SystemValue("DispatchThreadID")] tid : uint3)
{
    var value : int = doSomethingElse() + getStringHash("Hello \t\n\0x083 World");
    outputBuffer[tid.x] = value;
}

