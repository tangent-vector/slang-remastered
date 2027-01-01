// Subscript (ptr[index]) on a pointer taken from a mutable structured-buffer
// element via __getAddress (shader-slang/slang#12581).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[11 22 33 44], stride=4):name=dataBuffer
param dataBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ptr : int* = __getAddress(dataBuffer[0]);

    // CHECK: 11
    outputBuffer[0] = ptr[0];

    // CHECK: 22
    outputBuffer[1] = ptr[1];

    // CHECK: 33
    outputBuffer[2] = ptr[2];

    // CHECK: 44
    outputBuffer[3] = ptr[3];
}
