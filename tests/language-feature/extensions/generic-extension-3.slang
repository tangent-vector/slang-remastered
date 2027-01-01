// Test that multiple functions from different extensions are properly linked.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
interface IValuable
{
	func getValue() -> int;
}

extension<Int : __BuiltinIntegerType> Int : IValuable
{
	func getValue() -> int
	{
		return 0;
	}
}

extension<Float : __BuiltinFloatingPointType> Float : IValuable
{
	func getValue() -> int
	{
		return 1;
	}
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
	var i : uint = 0;
	var f : float = float(i) / float(10);

	// CHECK: 0
	outputBuffer[0] = i.getValue();

	// CHECK: 1
	outputBuffer[1] = f.getValue();
}