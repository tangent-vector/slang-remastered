// glsl-bool-ops.slang

// This test exists to ensure that binary operations on
// vectors of `bool` produce correct GLSL/SPIR-V output.

//TEST:COMPARE_COMPUTE(targets=all):

func test(val : uint) -> uint
{
	var a : bool2 = val > uint2(0);
	var b : bool2 = (val & uint2(1)) == 0;
	var c : bool2 = val < uint2(3);

	var d : bool2 = bool2(a && b);
	var e : bool2 = bool2(a || c);

	var f : bool2 = bool2(!(a & b));
	var g : bool2 = a | c;
	var h : bool2 = a ^ c;

	var t : uint2 = uint2(0);
	t = t*2 + d;
	t = t*2 + e;
	t = t*2 + f;
	t = t*2 + g;
	t = t*2 + h;

	var result : uint = 0;
	result = result*256 + t.x;
	result = result*256 + t.y;
	return result;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    outputBuffer[tid] = test(tid);
}
