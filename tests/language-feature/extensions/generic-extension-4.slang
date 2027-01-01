// Test that multiple functions from different extensions are properly linked through their respective witness table.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
interface IValuableImpl
{
	func getValue() -> int;
}

interface IValuable
{
	associatedtype Impl : IValuableImpl;
	func getImpl() -> Impl;
}

extension<Int : __BuiltinIntegerType> Int : IValuableImpl
{
	func getValue() -> int
	{
		return 0;
	}
}

extension<Float : __BuiltinFloatingPointType> Float : IValuableImpl
{
	func getValue() -> int
	{
		return 1;
	}
}

extension<ValuableImpl : IValuableImpl> ValuableImpl : IValuable
{
	typealias Impl = ValuableImpl;
	func getImpl() -> ValuableImpl
	{
		return this;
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
	outputBuffer[0] = i.getImpl().getValue();

	// CHECK: 1
	outputBuffer[1] = f.getImpl().getValue();
}