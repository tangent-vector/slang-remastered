// interface-conjunction.slang

// Test that we can compose interfaces with `&`

//TEST:COMPARE_COMPUTE(targets=all):

interface IFirst
{
    func getFirst() -> int;
}

interface ISecond
{
    func getSecond() -> int;
}

struct Pair : IFirst, ISecond
{
    var first : int;
    var second : int;

    func getFirst() -> int { return first; }
    func getSecond() -> int { return second; }
}

typealias IBoth = IFirst & ISecond;

func add<T : IBoth>(input : T) -> int
{
    return 2*input.getFirst() + input.getSecond();
}

func test(value : int) -> int
{
    var p : Pair = Pair(value, (value+1) * 256);
    return add(p);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
