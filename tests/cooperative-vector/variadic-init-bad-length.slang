//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int32_t>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let result = CoopVec<int32_t, 4>(1,2,3,4,5);
    // CHECK: error[E41400]: static assertion failed
    // CHECK: static assertion failed, number of arguments to CoopVec constructor must match number of elements

    for(var i : int = 0; i < result.getCount(); ++i)
        outputBuffer[i] = result[i];
}
