// simple-inline.slang

//TEST:COMPARE_COMPUTE(targets=all):

[ForceInline]
func test(r : int) -> int
{
    return r+2;
}

[ForceInline]
func testVoid(r : int, result : out int)
{
    if (r == 0)
    {
        result = 2;
        return;
    }
    result = r + 3;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    outputBuffer[0] = test(dispatchThreadID.x);
    var rs : int;
    testVoid(dispatchThreadID.x + 2, rs);
    outputBuffer[1] = rs;
}
