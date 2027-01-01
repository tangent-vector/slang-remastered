// Different specializations of a generic interface are distinct types.
// Assigning IProcessor<int> to IProcessor<float> is correctly rejected.

//TEST:SIMPLE(diag=CHECK):-target spirv -stage compute -entry computeMain

interface IProcessor<T : IArithmetic>
{
    func process(input : T) -> T;
}

struct FloatDoubler : IProcessor<float>
{
    func process(input : float) -> float { return input * 2.0; }
}

struct IntDoubler : IProcessor<int>
{
    func process(input : int) -> int { return input * 2; }
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var obj : IProcessor<float> = FloatDoubler();
    obj = IntDoubler();
//CHECK:            ^ type mismatch in expression
//CHECK:            ^ expected an expression of type 'IProcessor<float>', got 'IntDoubler'
    outputBuffer[0] = obj.process(5.0);
}
