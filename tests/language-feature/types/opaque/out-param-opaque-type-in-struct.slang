// out-opaque-type-in-struct.slang

// Test that a function/method can have an `out` parameter of
// aggregate type that includes an opaque type

//TEST:COMPARE_COMPUTE(targets=all):
struct Things
{
    var first : int;
    var rest : RWStructuredBuffer<int>;
}

//TEST_INPUT:set gThings = new Things { 1, ubuffer(data=[2 3 4 5], stride=4) }
param gThings : ConstantBuffer<Things>;

func getThings(outThings : out Things)
{
    outThings = gThings;
}

func test(val : int) -> int
{
    var things : Things;
    getThings(things);
    return things.first * (16 << val) + things.rest[val];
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
