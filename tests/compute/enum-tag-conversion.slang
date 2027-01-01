// enum-tag-conversion.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that a value of `enum` type can have an initializer
// that includes basic operations like type conversion.

enum RoseColors
{
    Red = 16u,
}

func test(val : int) -> int
{
	return val + int(RoseColors.Red);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    var val : int = int(tid);
    val = test(val);

    outputBuffer[tid] = val;
}