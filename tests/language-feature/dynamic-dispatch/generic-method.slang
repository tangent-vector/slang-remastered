//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    func calc<T : __BuiltinFloatingPointType>(x : T) -> T;
}

struct A : IInterface
{
    func calc<T : __BuiltinFloatingPointType>(x : T) -> T { return x * x * x; }
}

struct B : IInterface
{
    func calc<T : __BuiltinFloatingPointType>(x : T) -> T { return x * x; }
}

struct C : IInterface
{
    func calc<T : __BuiltinFloatingPointType>(x : T) -> T { return x; }
}

func f(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = A();
    else if (id == 1)
        obj = B();
    else
        obj = C();

    return obj.calc(x);
    // REPORT: note[E50103]: generated specialized dynamic dispatch code
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 2); // CHECK: 8
    outputBuffer[1] = f(1, 2); // CHECK: 4
}