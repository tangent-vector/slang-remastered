//TEST:COMPARE_COMPUTE(targets=all):

// Test that a loop with multiple `continue` sites works.
//
// The current Slang codegen strategy for `continue` ends
// up duplicating the "continue clause" for a `for` loop
// at each `continue` site, so it will stress-test any
// code that assumes a given instruction/block only
// appears once in the region tree.
//

func test(inVal : int) -> int
{
	var ii : int = inVal;
	for(;!bool(ii & 0x20); ii += 0x10)
	{
		if(ii == 2)
		{
			continue;
		}

		ii += 0x100;
		// there is an implicit `continue` here
	}

	return ii;
}

//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;
	var inVal : int = outputBuffer[tid];
	var outVal : int = test(inVal);
	outputBuffer[tid] = outVal;
}