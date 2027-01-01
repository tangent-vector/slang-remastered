//TEST:COMPARE_COMPUTE(targets=all): -output-using-type
func simpleTest<T : IArithmetic>(v0 : T, v1 : T) -> T
{
    if (v0 > T(0))
    {
        return v0 + v1;
    }
    else
    {
        return -v0 * v1;
    }
}

interface IMyInterface : IArithmetic
{
    func myMethod() -> int;
}

extension float : IMyInterface
{
    func myMethod() -> int { return 4; }
}

extension double : IMyInterface
{
    func myMethod() -> int { return 8; }
}

func genTest<T : IMyInterface>(v0 : T, v1 : T) -> int
{
    var v : vector<T, 2> = vector<T, 2>(v0, v1);
    return (v.x + v.y).myMethod();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    outputBuffer[tid] = int(simpleTest<float>(1.0f, 2.0f)) + genTest<float>(1.0f, 2.0f);
}
