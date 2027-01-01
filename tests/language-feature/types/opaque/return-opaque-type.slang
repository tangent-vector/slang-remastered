// return-opaque-type.slang

// Test that a function/method can return a value of an opaque type.

//TEST:COMPARE_COMPUTE(targets=all):

struct Stuff
{
    var things : RWStructuredBuffer<int>;

    func getThings() -> RWStructuredBuffer<int> { return things; }
}

//TEST_INPUT:set gStuff = new Stuff { ubuffer(data=[16 17 18 19], stride=4) }
param gStuff : ConstantBuffer<Stuff>;

func test(val : int) -> int
{
    return gStuff.getThings()[val];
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
