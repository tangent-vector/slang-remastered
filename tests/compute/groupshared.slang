// groupshared.slang

//TEST:COMPARE_COMPUTE(targets=all):-shaderobj
//TEST:COMPARE_COMPUTE(targets=vk):
// Not supported in LLVM: barriers are not currently available

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out, name=gBuffer
param gBuffer : RWStructuredBuffer<int>;

@Compile let A : int = 4;
@Compile let B : int = 1;
@Compile let THREAD_COUNT : int = A * B;

@Group var gA : int[THREAD_COUNT];
func test(val : int) -> int
{
	var val : int = val;
	gA[val] = val;
	GroupMemoryBarrierWithGroupSync();
	val = gA[val ^ 1];

/* TODO: once function-scope `static` works
	static groupshared int gB[THREAD_COUNT];

	gB[val] = val;
	GroupMemoryBarrierWithGroupSync();
	val = gB[val ^ 2];
*/

	return val;
}

[shader("compute")]
[numthreads(THREAD_COUNT, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var val : int = int(tid);
	val = test(val);
	gBuffer[tid] = val;
}
