// Test tuple comparison.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[1 2 3 4], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var t = makeTuple(1, 2, 2.0);
    var u = makeTuple(1, 3, 2.0);

    // CHECK: 1
    if (t._0_2 == u._0_2 && t != u)
        outputBuffer[0] = 1;

    var result : int = 1;
    if (t < t) result = 0;
    if (!(t <= t)) result = 0;
    if (t != t) result = 0;
    if (t > t) result = 0;
    if (!(t >= t)) result = 0;

    if (!(t < u)) result = 0;
    if (!(t <= u)) result = 0;
    if (!(t != u)) result = 0;
    if (t == u) result = 0;
    if (t > u) result = 0;
    if (t >= u) result = 0;

    if (!(u > t)) result = 0;
    if (!(u >= t)) result = 0;
    if (!(u != t)) result = 0;
    if (u == t) result = 0;
    if (u < t) result = 0;
    if (u <= t) result = 0;

    // CHECK: 1
    outputBuffer[1] = result;
}
