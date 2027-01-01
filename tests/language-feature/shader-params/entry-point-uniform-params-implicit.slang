// entry-point-uniform-params-implicit.slang

// Test that slang can treat a compute shader parameter as `uniform` without explicit `uniform` keyword.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -xslang -Wno-38040
//TEST:SIMPLE(filecheck=WARNING): -target spirv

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
// WARNING: warning[E38040]
	d : Data,

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
	@Uniform outputBuffer : RWStructuredBuffer<int>,

	[SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal, d.a, d.b);
    outputBuffer[tid] = outVal;

    // CHECK: 102
    // CHECK: 203
    // CHECK: 304
    // CHECK: 405
}
