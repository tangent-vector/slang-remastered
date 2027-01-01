//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

interface IV : IDifferentiablePtrType{
	func get() -> int;
}

struct V : IV
{
	typealias Differential = This;

	func get() -> int
	{
		return 12;
	}
}

func g<T:IV>(obj : DifferentialPtrPair<T>) -> int
	where T.Differential == T
{
	return obj.d.get();
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;
[shader("compute")]
entry_point computeMain()
{
	var v : V = V();
	var p : DifferentialPtrPair<V> = DifferentialPtrPair<V>(v, v);

	// BUFFER: 12
	outputBuffer[0] = g(p);
}
