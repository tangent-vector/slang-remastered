//TEST:COMPARE_COMPUTE(targets=all): -output-using-type
struct MyGenType<T : IArithmetic, let n : int>
{
    var value : T;
    func compute() -> T { return value * T(n); }
}

typealias IntMyGenType<let n : int> = MyGenType<int, n>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var obj : IntMyGenType<2>;
    obj.value = 2;
    outputBuffer[tid] = obj.compute();
}
