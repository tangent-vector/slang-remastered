//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

enum MyFlags
{
    A,B,C
}

func test(f1 : MyFlags) -> bool
{
    return f1 == MyFlags(uint(1));
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var outVal : int = test(MyFlags.B) ? 1 : 0;
    // CHECK: 1
    outputBuffer[0] = outVal;
}
