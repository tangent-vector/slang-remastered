//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    func calc(x : float) -> float;
}

struct A : IInterface
{
    var factor : float;
    func calc(x : float) -> float { return x * x * factor; }
}

struct B : IInterface
{
    var factor : float;
    var offset : float;
    func calc(x : float) -> float { return x * x * factor + offset; }
}

struct C : IInterface
{
    func calc(x : float) -> float { return x; }
}

func f(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = A(x);
    else
        obj = B(x, x);

    return obj.calc(x);
    // REPORT: note[E50102]: generated dynamic dispatch code
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 3); // CHECK: 27
    outputBuffer[1] = f(1, 3); // CHECK: 30
}