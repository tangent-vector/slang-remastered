// Test WavePrefixMin and WavePrefixMax - exclusive prefix min/max operations
// These are equivalent to GLSL subgroupExclusiveMin/Max

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[numthreads(8, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : uint = dispatchThreadID.x;

    // Test WavePrefixMin with increasing values
    // Lane 0 gets identity (max value), lane i gets min(val[0], ..., val[i-1])
    // Values: lane 0=10, lane 1=11, lane 2=12, ...
    // PrefixMin results: lane 0=max, lane 1=10, lane 2=10, lane 3=10, ...
    var valueMin : int = int(idx + 10);
    var prefixMinResult : int = WavePrefixMin(valueMin);

    // Test WavePrefixMax with increasing values
    // Lane 0 gets identity (min value), lane i gets max(val[0], ..., val[i-1])
    // Values: lane 0=10, lane 1=11, lane 2=12, ...
    // PrefixMax results: lane 0=min, lane 1=10, lane 2=11, lane 3=12, ...
    var valueMax : int = int(idx + 10);
    var prefixMaxResult : int = WavePrefixMax(valueMax);

    // For lane 0, the prefix operations return identity values which are implementation-defined
    // For lanes > 0, we can verify the results
    var minOk : bool = true;
    var maxOk : bool = true;

    if (idx > 0)
    {
        // PrefixMin should return 10 (the minimum of all previous lanes)
        minOk = (prefixMinResult == 10);
        // PrefixMax should return idx + 9 (the maximum of all previous lanes)
        maxOk = (prefixMaxResult == int(idx + 9));
    }

    // Test vector versions
    var vecValue : float2 = float2(float(idx + 5), float(20 - idx));
    var vecMinResult : float2 = WavePrefixMin(vecValue);
    var vecMaxResult : float2 = WavePrefixMax(vecValue);

    var vecMinOk : bool = true;
    var vecMaxOk : bool = true;
    if (idx > 0)
    {
        // For x component (increasing): prefixMin should be 5
        vecMinOk = (vecMinResult.x == 5.0f);
        // For y component (decreasing from 20): prefixMax should be 20
        vecMaxOk = (vecMaxResult.y == 20.0f);
    }

    var result : uint = uint((minOk ? 1 : 0) | (maxOk ? 2 : 0) | (vecMinOk ? 4 : 0) | (vecMaxOk ? 8 : 0));
    outputBuffer[idx] = result;

    // All lanes should have all bits set (0xF = 15)
    // CHECK-COUNT-8: F
}

