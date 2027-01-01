//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

func test<T:__BuiltinFloatingPointType>(v0 : T, v1 : T) -> T
{
    return T(3.0);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var outVal : float = test<float>(1.0, 2.0);
	outputBuffer[dispatchThreadID.x] = outVal;
}