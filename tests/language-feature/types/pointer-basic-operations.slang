// Dereference a pointer to a mutable structured-buffer element with *, ->, and .
// (shader-slang/slang#12581).

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Pair
{
    var x : int;
    var y : int;
}

//TEST_INPUT:ubuffer(data=[10 20 0 0], stride=8):name=dataBuffer
param dataBuffer : RWStructuredBuffer<Pair>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ptr : Pair* = __getAddress(dataBuffer[0]);

    var val : Pair = *ptr;
    // CHECK: 10
    outputBuffer[0] = val.x;

    // CHECK: 20
    outputBuffer[1] = ptr->y;

    // `.` also dereferences a pointer in Slang.
    // CHECK: 10
    outputBuffer[2] = ptr.x;

    ptr.y = 99;
    // CHECK: 99
    outputBuffer[3] = dataBuffer[0].y;
}
