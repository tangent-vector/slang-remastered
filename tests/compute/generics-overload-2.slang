//TEST:COMPARE_COMPUTE(targets=all):

// Test overload resolution for nested generic definitions

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;


struct Foo<T : __BuiltinFloatingPointType>
{
	func test(index : uint, x : T) -> T
    {
        return __realCast<T, float>(1.0f);
	}

	func test<let N: int>(index : vector<uint, N>, x : T) -> T
    {
        return __realCast<T, float>(2.0f);
	}
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
	var tid : uint = dispatchThreadID.x + 2;

	var obj : Foo<float>;

	var outVal : float = obj.test(tid, 0.0f);
	outputBuffer[0] = outVal; // Expect: 1

	var outVal2 : float = obj.test(uint2(tid, tid), 0.0f);
	outputBuffer[1] = outVal2; // Expect: 2
}