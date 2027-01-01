// gh-14259-hlsl-double-literal-suffix-fxc.slang

// A `double` literal in arithmetic keeps all 64 bits on every HLSL profile, including the SM 5.0
// profile that FXC compiles. FXC reads an unsuffixed floating-point literal as a 32-bit `float`,
// so the emitted literal carries the `L` suffix. With `0.1` read as a `float`, the low word of
// the product would be `A0000000` instead of `9999999A`.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-render-feature double
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // The operand depends on the thread ID, so the product is computed by the shader rather than
    // folded by Slang.
    var d : double = double(tid.x + 2);
    // HLSL: {{.*}} * 0.10000000000000001L
    var product : double = d * 0.1l;

    var low : uint;
    var high : uint;
    asuint(product, low, high);
    outputBuffer[0] = low;
    outputBuffer[1] = high;

    // BUF: 9999999A
    // BUF-NEXT: 3FC99999
}
