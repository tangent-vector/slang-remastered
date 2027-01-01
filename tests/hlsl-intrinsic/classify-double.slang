//TEST:COMPARE_COMPUTE(targets=all):-render-feature double
// Not supported in WGSL: Double and other unsupported scalar types

// inf, -inf, nan, finite
//TEST_INPUT:ubuffer(data=[ 0 0x7ff00000 0 0xfff00000 0xffffffff 0x7fffffff 1 0], stride=4):name inputBuffer
param inputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var low : uint = inputBuffer[idx * 2 + 0];
    var high : uint = inputBuffer[idx * 2 + 1];

    var v : double = asdouble(low, high);

    var flags : int = 0;

    flags |= isnan(v) ? 1 : 0;
    flags |= isfinite(v) ? 2 : 0;
    flags |= isinf(v) ? 4 : 0;

    outputBuffer[idx] = flags;
}
