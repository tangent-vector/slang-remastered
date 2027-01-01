// Float16 not supported on CPU currently
// Doesn't work on FXC

//TEST:COMPARE_COMPUTE(targets=vk):-render-feature int16,half -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0  0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(8, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    // 1
    var m : float16_t = asfloat16(uint16_t(0x3c00));

    var v : float16_t = asfloat16(uint16_t(0x3c00 + (idx << 8))) + m;
    var f : float = v;

    outputBuffer[idx] = f;
}
