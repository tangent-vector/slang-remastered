// entry-point-uniform-params.slang
//TEST:COMPARE_COMPUTE(targets=all):
// Test that a shader can be written that
// only uses entry point `uniform` parameters,
// without any global parameters.

struct Data
{
	var a : int;
	var b : int;
}

func test(val : int, a : int, b : int) -> int
{
	return a*(val+1) + b*(val+2);
}

[numthreads(4, 1, 1)]
[shader("compute")]
entry_point computeMain(

//TEST_INPUT:uniform(data=[256 1]):name=d
	@Uniform d : Data,

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
	@Uniform outputBuffer : RWStructuredBuffer<int>,

	[SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal, d.a, d.b);
    outputBuffer[tid] = outVal;
}
