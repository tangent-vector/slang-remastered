//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    static func calc(x : float) -> float;
}

struct A : IInterface
{
    static func calc(x : float) -> float { return x * x * x; }
}

struct B : IInterface
{
    static func calc(x : float) -> float { return x * x; }
}

struct C : IInterface
{
    static func calc(x : float) -> float { return x; }
}

struct D : IInterface
{
    static func calc(x : float) -> float { return x * x * x * x; }
}

struct E : IInterface
{
    static func calc(x : float) -> float { return x * x * x * x; }
}

func calc<T : IInterface>(obj : T, y : float) -> float
{
    return T.calc(y);
    // REPORT-DAG: note[E50102]: generated dynamic dispatch code
    // REPORT-DAG: note[E50102]: generated dynamic dispatch code
}

func f(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = A();
    else
        obj = B();

    return calc(obj, x); // Specialized for A & B.
}

func g(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = C();
    else
        obj = D();

    return calc(obj, x); // Specialized for C & D.
}


[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 2); // CHECK: 8
    outputBuffer[1] = f(1, 2); // CHECK: 4

    outputBuffer[2] = g(0, 2); // CHECK: 2
    outputBuffer[3] = g(1, 2); // CHECK: 16
}