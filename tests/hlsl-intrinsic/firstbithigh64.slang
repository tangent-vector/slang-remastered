//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : bool = true;
    result = result && firstbithigh(0ll) == -1;
    result = result && firstbithigh(1ull) == 0;
    result = result && firstbithigh(2ll) == 1;
    result = result && firstbithigh(3ull) == 1;
    result = result && firstbithigh(4ll) == 2;
    result = result && firstbithigh(5ull) == 2;
    result = result && firstbithigh(6ll) == 2;
    result = result && firstbithigh(7ull) == 2;
    result = result && firstbithigh(8ll) == 3;
    result = result && firstbithigh(1llu << 36) == 36;

    result = result && firstbithigh(-1ll) == -1;
    result = result && firstbithigh(-2ll) == 0;
    result = result && firstbithigh(-3ll) == 1;
    result = result && firstbithigh(-4ll) == 1;
    result = result && firstbithigh(-5ll) == 2;
    result = result && firstbithigh(-6ll) == 2;
    result = result && firstbithigh(-7ll) == 2;
    result = result && firstbithigh(-8ll) == 2;
    result = result && firstbithigh(-9ll) == 3;

    outputBuffer[0] = uint((result == true) ? 1 : 0);
}

// CHECK: 1
