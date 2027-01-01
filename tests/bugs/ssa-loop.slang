// ssa-loop.slang

// Bug related to SSA form for loops

//TEST:COMPARE_COMPUTE(targets=all):

func test(val : int) -> int
{
    var N : int = val;
    var x : int = 0;
    var y : int = 1;
    for(var i : int = 0; i < N; ++i)
    {
        var t : int = x;
        x = y;
        y = t;
    }
    return x*16 + y;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inputVal : int = tid;
    var outputVal : int = test(inputVal);
    gOutputBuffer[tid] = outputVal;
}
