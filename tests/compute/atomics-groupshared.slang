// atomics-groupshared.slang

//TEST:COMPARE_COMPUTE(targets=all):-shaderobj
// Not supported in WGSL: Use of traditional atomics intrinsics (InterlockedXXX functions)
// Not supported in LLVM: atomics are not currently available

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer

param outputBuffer : RWStructuredBuffer<uint>;

@Group var shared : uint[4];

func test(val : uint) -> uint
{
    var originalValue : uint;

    shared[val] = 0;

    GroupMemoryBarrierWithGroupSync();

    var originalSum : uint = 0;

    InterlockedAdd(shared[val],         val,         originalValue);
    originalSum += originalValue;

    InterlockedAdd(shared[val ^ 1],     val*16,     originalValue);
    originalSum += originalValue;

    InterlockedAdd(shared[val ^ 2],     val*16*16,     originalValue);
    originalSum += originalValue;

    GroupMemoryBarrierWithGroupSync();

    return shared[val] ^ originalSum;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var val : uint = test(tid);
    outputBuffer[tid] = val;
}
