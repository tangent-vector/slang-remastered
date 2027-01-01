// out-opaque-type.slang

// Test that a function/method can have an `out` parameter of opaque type

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:set gThings = ubuffer(data=[16 17 18 19], stride=4)
param gThings : RWStructuredBuffer<int>;


func getThings(things : out RWStructuredBuffer<int>)
{
    things = gThings;
}

func test(val : int) -> int
{
    var t : RWStructuredBuffer<int>;
    getThings(t);
    return t[val];
}

//TEST_INPUT:set gOutput = out ubuffer(data=[0 0 0 0], stride=4)
param gOutput : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    gOutput[tid] = outVal;
}
