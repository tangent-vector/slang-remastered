// paren-insertion-bug.slang

// Confirm that precedence is correctly handled
// for cast from scalar to vector.

//TEST:COMPARE_COMPUTE(targets=all):

func test(a : float) -> int
{
	// This line performs a cast from a scalar result to a vector
	var b : float3 = pow(a, 2.0);

	// If the computation of `b` above gets folded into this
	// line of code (and we expect it to) we need to correctly
	// parenthesize the generated cast so that the `.xyz` swizzle
	// applies to the result of the cast, rather than the input.
	//
	return int(float4(b.xyz * 2.0, 1.0).x);
}


//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var inVal : uint = tid;
	var outVal : uint = uint(test(float(inVal)));

	outputBuffer[tid] = outVal;
}
