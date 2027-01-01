//TEST:COMPARE_COMPUTE(targets=all): -xslang -Wno-41024
//TEST_INPUT:ubuffer(data=[0 1 2 3], stride=4):out,name outputBuffer

// Test that "operator comma" works as expected

@Strand var a : int = 0;

func setA(val : int) -> int
{
	a = val;
	return 0;
}

func getA() -> int
{
	return a;
}

func test(inVal : int) -> int
{
	var x : int = (setA(inVal), getA());
	return x * 16;
}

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