//TEST:COMPARE_COMPUTE(targets=all):

// Confirm that generics syntax can be used in user
// code and generates valid output.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface ISimple
{
    associatedtype U;
    func addt(v0 : U, v1 : U) -> U;
}

struct Simple : ISimple
{
    typealias U = float;
    func addt(v0 : U, v1 : float) -> U
    {
        return v0 + v1;
    }
}

func test<T:ISimple>(simple : T, v0 : T.U, v1 : T.U) -> T.U
{
    return simple.addt(v0, v1);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var s : Simple;
	var outVal : float = test<Simple>(s, 2.0, 1.0); // == 3.0
	outputBuffer[dispatchThreadID.x] = outVal;
}