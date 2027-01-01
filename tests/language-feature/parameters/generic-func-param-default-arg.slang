// generic-func-param-default-arg.slang

// Test that generic functions can have default argument values on their parameters.

//TEST:COMPARE_COMPUTE(targets=all):


interface IValue
{
    init();

    func plusA(other : This) -> This;
    func plusB(other : int) -> This;
}

func sum<T : IValue>(value : T, other : T = T(), extra : int = 0) -> T
{
    return value.plusA(other).plusB(extra);
}

struct Simple : IValue
{
    var val : int;

    init() { val = 0; }
    init(val : int) { this.val = val; }

    func plusA(other : Simple) -> Simple { return Simple(val + other.val); }
    func plusB(other : int) -> Simple { return Simple(val + other); }
}

func test(val : int) -> int
{
    let s = Simple(val);
    return sum<Simple>(s).val + 16*sum(s).val;
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gBuffer
param gBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : int)
{
    gBuffer[tid] = test(tid);
}
