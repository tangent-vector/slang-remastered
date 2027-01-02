//TEST:COMPARE_COMPUTE(targets=all):-Xslang... -Wno-unrecommended-implicit-conversion -X.

// Test to check warning disable

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var v : uint = dispatchThreadID.x;
    // This coercion loses data and would normally produce a warning
    var v1 : int16_t = int16_t(v);

    outputBuffer[dispatchThreadID.x] = uint(v1);
}