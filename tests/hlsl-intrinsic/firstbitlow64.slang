//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : bool = true;
    result = result && firstbitlow(0ll) == -1;
    result = result && firstbitlow(1ull) == 0;
    result = result && firstbitlow(2ll) == 1;
    result = result && firstbitlow(3ull) == 0;
    result = result && firstbitlow(4ll) == 2;
    result = result && firstbitlow(5ull) == 0;
    result = result && firstbitlow(6ll) == 1;
    result = result && firstbitlow(7ull) == 0;
    result = result && firstbitlow(8ll) == 3;
    result = result && firstbitlow(1llu << 36) == 36;

    result = result && firstbitlow(-1ll) == 0;
    result = result && firstbitlow(-2ll) == 1;
    result = result && firstbitlow(-3ll) == 0;
    result = result && firstbitlow(-4ll) == 2;
    result = result && firstbitlow(-5ll) == 0;
    result = result && firstbitlow(-6ll) == 1;
    result = result && firstbitlow(-7ll) == 0;
    result = result && firstbitlow(-8ll) == 3;
    result = result && firstbitlow(-9ll) == 0;

    outputBuffer[0] = uint((result == true) ? 1 : 0);
}

// CHECK: 1
