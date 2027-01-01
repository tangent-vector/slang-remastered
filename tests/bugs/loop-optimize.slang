//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func test(v : inout float, i : int)
{
    var i : int = i;
    while (true)
    {
        i--;
        if (i < 2)
        {
            v += 1.0;
            return;
        }
    }
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v : float = 2.0;
    test(v, 3);
    outputBuffer[0] = v; // Expect 3.0
}