// entry-point-uniform-params.slang

// Confirm that `uniform` parameters on
// entry points are allowed, and work as expected.

//TEST:COMPARE_COMPUTE(targets=all):

struct Signs
{
	var a : int;
}

struct Stuff
{
	var b : int;
}

struct Things
{
	var c : int;
}

// A shader parameter at global scope should be assigned
// a register/binding before any related to the entry point.

//TEST_INPUT:cbuffer(data=[1 0 0 0]):name=signs
param signs : ConstantBuffer<Signs>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain(
//TEST_INPUT:uniform(data=[2]):name=stuff
	@Uniform stuff : Stuff,
//TEST_INPUT:uniform(data=[3]):name=things
	@Uniform things : Things,

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
	@Uniform outputBuffer : RWStructuredBuffer<int>,

	[SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
	var tid : int = dispatchThreadID.x;

	var val : int = 0;
	val = val*16 + signs.a;
	val = val*16 + stuff.b;
	val = val*16 + things.c;
	val = val*16 + tid;

	outputBuffer[tid] = val;
}
