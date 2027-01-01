//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that generics syntax can be used in user
// code and generates valid output.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct Simple
{
    func getVal() -> float {return 1.0;}
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : Simple;
	var outVal : float = s.getVal();
	outputBuffer[dispatchThreadID.x] = outVal;
}