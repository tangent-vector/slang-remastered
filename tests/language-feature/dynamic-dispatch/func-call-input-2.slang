//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    func calc(x : float) -> float;
}

struct A : IInterface
{
    func calc(x : float) -> float { return x * x * x; }
}

struct B : IInterface
{
    func calc(x : float) -> float { return x * x; }
}

struct C : IInterface
{
    func calc(x : float) -> float { return x; }
}

struct D : IInterface
{
    func calc(x : float) -> float { return x + x * x; }
}

struct E : IInterface
{
    func calc(x : float) -> float { return x * x + x * 3; }
}

func factoryAB(id : uint, x : float) -> IInterface
{
    if (id == 0)
        return A();
    else
        return B();
}

func factoryCD(id : uint, x : float) -> IInterface
{
    if (id == 0)
        return C();
    else
        return D();
}

// Should lower to accept A, B, C or D (but not E)
func calc(obj : IInterface, y : float) -> float
{
    return obj.calc(y);
    // REPORT: note[E50102]: generated dynamic dispatch code
    // REPORT: note[E50102]: generated dynamic dispatch code
}

func f(id : uint, x : float) -> float
{
    var obj : IInterface = factoryAB(id, x);
    return calc(obj, x);
}

func g(id : uint, x : float) -> float
{
    var obj : IInterface = factoryCD(id, x);
    return calc(obj, x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 3); // CHECK: 27
    outputBuffer[1] = f(1, 3); // CHECK: 9
    outputBuffer[2] = g(0, 3); // CHECK: 3
    outputBuffer[3] = g(1, 3); // CHECK: 12
}