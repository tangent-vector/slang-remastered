//TEST:COMPARE_COMPUTE(targets=all):

// Test dynamic dispatch code gen for static member functions
// of associated type.
[anyValueSize(8)]
interface IGetter
{
    func getVal() -> int;
}
[anyValueSize(8)]
interface IAssoc
{
    func get() -> int;
    static func getBase<T:IGetter>(getter : T) -> int;
}
[anyValueSize(16)]
interface IInterface
{
    associatedtype Assoc : IAssoc;
	func Compute(inVal : int) -> int;
}

struct GetterImpl : IGetter
{
    func getVal() -> int { return 1; }
}

func GenericCompute<T:IInterface>(obj : T, inVal : int) -> int
{
    var getter : GetterImpl;
	return obj.Compute(inVal) + T.Assoc.getBase(getter);
}

struct Impl : IInterface
{
    struct Assoc : IAssoc
    {
        var val : int;
        func get() -> int { return val; }
        static func getBase<T:IGetter>(t : T) -> int { return t.getVal(); }
    }
    var base : int;
	func Compute(inVal : int) -> int { return base + inVal * inVal; }
}

func test(inVal : int) -> int
{
    var obj : Impl;
    obj.base = 1;
	return GenericCompute<Impl>(obj, inVal);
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
