// generic-ref-param-opaque-type.slang

// Test that generic functions can take `inout` and `out` parameters whose type is specialized to
// an opaque type, whether the calls are inlined or not. With debug information, the debug variable
// of a reference parameter is declared at the storage the parameter refers to, and that
// declaration is created on the generic body before `T` is known to be a resource.

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:set gX = ubuffer(data=[16 17 18 19], stride=4)
param gX : RWStructuredBuffer<int>;

//TEST_INPUT:set gY = ubuffer(data=[3 6 9 12], stride=4)
param gY : RWStructuredBuffer<int>;

func swapGeneric<T>(a : inout T, b : inout T)
{
    var t : T = a;
    a = b;
    b = t;
}

func assignGeneric<T>(dst : out T, src : T)
{
    dst = src;
}

[noinline]
func swapGenericNoInline<T>(a : inout T, b : inout T)
{
    var t : T = a;
    a = b;
    b = t;
}

[noinline]
func assignGenericNoInline<T>(dst : out T, src : T)
{
    dst = src;
}

func test(val : int) -> int
{
    var f : RWStructuredBuffer<int> = gX;
    var g : RWStructuredBuffer<int>;
    assignGeneric(g, gY);

    swapGeneric(f, g);

    return f[val] * 256 + g[val];
}

func testNoInline(val : int) -> int
{
    var f : RWStructuredBuffer<int> = gX;
    var g : RWStructuredBuffer<int>;
    assignGenericNoInline(g, gY);

    swapGenericNoInline(f, g);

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
    // A mismatch between the inlined and the non-inlined calls produces -1.
    if (testNoInline(inVal) != outVal)
        outVal = -1;
    gOutput[tid] = outVal;
}
