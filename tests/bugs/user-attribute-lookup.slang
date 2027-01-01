//TEST:COMPARE_COMPUTE(targets=all):
// LLVM disabled due to missing texture support.
//TEST_INPUT: Sampler:name samplerState

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// To test for a bug where a user attribute, gets incorrectly looked up
// as a cached lookup made before creation will make it multiply defined.

// Define an attribute that will appear in reflection
[__AttributeUsage(_AttributeTargets.Var)]
struct StaticSamplerAttribute {}

struct Thing
{
    [StaticSampler] var samplerState1 : SamplerState;
    [StaticSampler] var samplerState2 : SamplerState;
}

[StaticSampler] param samplerState : SamplerState;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : float = float(tid);

	outputBuffer[tid] = int(inVal);
}


