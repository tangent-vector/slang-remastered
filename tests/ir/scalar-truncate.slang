//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
     {
        var a : int16_t = 30000;      // 0x00007530 -> 0x7530 (30000) in 16-bit.
        var b : int16_t = int16_t(-200000);    // 0xfffcf2c0 -> Truncated to 0xf2c0 (-3392) in 16-bit.
        outputBuffer[0] = asuint(int(a));
        outputBuffer[1] = asuint(int(b));
    }
}
