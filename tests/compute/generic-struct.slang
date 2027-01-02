//TEST:COMPARE_COMPUTE(targets=all):

// Check that user code can declare and use a generic
// `struct` type.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct GenStruct<T>
{
	var x : T;
	var y : T;
}

func test<T>(val : T) -> T
{
	var gs : GenStruct<T>;
	gs.x = val;
	gs.y = val;
	return gs.x;
}


[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x;

	var outVal : float = 0;

	outVal += float(test<uint>(tid));
	outVal += test<float>(float(tid) * 16.0f);

	outputBuffer[tid] = int(outVal);
}