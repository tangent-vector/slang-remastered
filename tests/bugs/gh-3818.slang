//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IOperation
{
    [mutating]
    func Store(v : float);

    func Load() -> float;
}

struct TOperationMax : IOperation
{
    var result : float;

    [mutating]
    func Store(v : float)
    {
        result = v;
    }

    func Load() -> float
    {
        return result;
    }
}

func Run(op : inout IOperation, val : float) -> float
{
    op.Store(val);
    return op.Load();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[numthreads(4, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var opMax : TOperationMax;
    opMax.result = 0.0f;
    var val : float = 2.0f;
    var op : IOperation = opMax;
    var result : float = Run(op, val);
    // CHECK: 2.0
    outputBuffer[0] = result;
}
