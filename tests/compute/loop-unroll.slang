//TEST:COMPARE_COMPUTE(targets=all):
// Note VK output is not loop unrolled
// Not supported in WGSL: Arrays of textures or buffers

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out, name buffers[0]
//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):name buffers[1]
//TEST_INPUT:ubuffer(data=[1 2 3 0], stride=4):name buffers[2]

// Check that we propagate the `[unroll]` attribute
// through to HLSL output correctly.
//
// If we neglect to generate the attribute in the output,
// it will generate a warning output from fxc, and the
// test will fail to match the expected output.

param buffers : RWStructuredBuffer<int>[3];

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	// Note: using `unroll` as a variable name to validate that
	// the lookup process for attribute names doesn't run into
	// problems because of local declarations with the same name.
	var unroll : int = buffers[2][tid];

	[unroll]
	for(var ii : int = 0; ii < 2; ii++)
	{
		unroll = buffers[ii + 1][unroll];
	}

	buffers[0][tid] = unroll;
}
