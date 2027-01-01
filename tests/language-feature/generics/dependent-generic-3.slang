//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IOperation<T : __BuiltinFloatingPointType>
{
  static func apply(lhs : T, rhs : T) -> T;
}

func applyOp<T:__BuiltinFloatingPointType, TOp:IOperation<T>>(lhs : T, rhs : T) -> T
{
  return TOp.apply(lhs, rhs);
}

struct AddOp<T : __BuiltinFloatingPointType> : IOperation<T>
{
    static func apply(lhs : T, rhs : T) -> T
    {
        return lhs + rhs;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    let result = applyOp<float, AddOp<float>>(1.0, 2.0);

    // CHECK: 3
    outputBuffer[0] = int(result);
}
