// optional.slang

// Test that `Optional` construction and conversion works.

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[anyValueSize(8)]
interface IFoo
{
    func method() -> int;
}

//TEST_INPUT: type_conformance Impl1:IFoo = 0
struct Impl1 : IFoo
{
    var data : int;
    func method() -> int { return data; }
}

func getVal(shouldHaveVal : bool) -> Optional<Impl1>
{
    if (shouldHaveVal)
    {
        var val : Impl1;
        val.data = 1;
        return val;
    }
    return none;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let v1 = getVal(true);
    let v2 = getVal(false);
    var result : int = 0;
    if (v1.hasValue)
        result += v1.value.data;
    if (v2.hasValue)
        result += v2.value.data;
    outputBuffer[0] = result;
    if (v1 != none)
        result += v1.value.data;
    if (!(v2 == none))
        result += v2.value.data;
    outputBuffer[1] = result;

}
