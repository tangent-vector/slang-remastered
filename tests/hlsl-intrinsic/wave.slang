//TEST:COMPARE_COMPUTE(targets=vk):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var value : int = 0;

    value |= WaveActiveAllTrue(idx < 4 ) ? 1 : 0;
    value |= WaveActiveAnyTrue(idx == 2) ? 2 : 0;
    value |= WaveActiveAnyTrue(idx == -1) ? 4 : 0;
    value |= WaveActiveAllTrue(idx == 3) ? 8 : 0;

    var sum : int = WaveActiveSum(idx);
    value |= (sum << 4);

    // TODO(JS):
    // This result is unexpected. I expect 1 * 2 * 1 * 2 = 4. But we get 0 on DX (so disable for now). On CUDA I get 4.
    // int product = WaveActiveProduct((idx & 1) + 1);
    /// value |= (product << 8);

    // TODO(JS): NOTE! This only works with uint, *NOT* int on HLSL/DXC.
    // We need to update the core module to reflect this.
    var xor : uint = WaveActiveBitXor(uint(idx + 1));
    value |= int(xor << 12);

    outputBuffer[idx] = value;
}
