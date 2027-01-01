//TEST:COMPARE_COMPUTE(targets=all):

// Ensure that Slang `ParameterBlock` type is lowered
// to HLSL in the fashion that we expect.

struct P
{
	var buffer : RWStructuredBuffer<int>;
}

//TEST_INPUT: set block0 = new{ out ubuffer(data=[0 0 0 0], stride=4) }
param block0 : ParameterBlock<P>;

//TEST_INPUT: set block1 = new{ ubuffer(data=[0 1 2 3], stride=4) }
param block1 : ParameterBlock<P>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : int = block1.buffer[tid];

	var outVal : int = inVal;

	block0.buffer[tid] = outVal;
}
