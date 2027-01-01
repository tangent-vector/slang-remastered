// atomics.slang

//TEST:COMPARE_COMPUTE(targets=all):-shaderobj
// Not supported in WGSL: Use of traditional atomics intrinsics (InterlockedXXX functions)
// Not supported in LLVM: atomics are not currently available

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out, name outputBuffer

param outputBuffer : RWStructuredBuffer<uint>;

func test(val : uint)
{
    var originalValue : uint;

	InterlockedAdd(outputBuffer[val], 		val, 		originalValue);
	InterlockedAdd(outputBuffer[val ^ 1], 	val*16, 	originalValue);
	InterlockedAdd(outputBuffer[val ^ 2], 	val*16*16, 	originalValue);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    test(tid);
}
