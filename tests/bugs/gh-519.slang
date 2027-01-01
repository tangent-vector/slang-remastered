//TEST:COMPARE_COMPUTE(targets=all):

// This bug involved incorrect computation of the successor
// blocks for a `switch`, which led to incorrect SSA form.

func test(val : int) -> int
{
    var tmp : int = 0;
    switch(val)
    {
    case 0:
        tmp = 1;
        break;

    case 1:
        tmp = 2;
        break;

    case 2:
        tmp = 3;
        break;

    default:
        tmp = val + 1;
        break;
    }
    return tmp;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var val : int = int(tid);
    val = test(val);
    gBuffer[tid] = val;
}