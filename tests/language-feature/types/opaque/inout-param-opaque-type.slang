// inout-param-opaque-type.slang

// Test that a function/method can have an `out` parameter of opaque type

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:set gX = ubuffer(data=[16 17 18 19], stride=4)
param gX : RWStructuredBuffer<int>;

//TEST_INPUT:set gY = ubuffer(data=[3 6 9 12], stride=4)
param gY : RWStructuredBuffer<int>;

func swap(
    a : inout RWStructuredBuffer<int>,
    b : inout RWStructuredBuffer<int>)
{
    var t : RWStructuredBuffer<int> = a;
    a = b;
    b = t;
}

func test(val : int) -> int
{
    var f : RWStructuredBuffer<int> = gX;
    var g : RWStructuredBuffer<int> = gY;

    swap(f, g);

    return f[val] * 256 + g[val];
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
