//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IInterface
{
    func withOffset(offset : float) -> This;
    func calc(x : float) -> float;
}

struct A : IInterface
{
    var factor : float;
    func withOffset(offset : float) -> A { return A(factor + offset); }
    func calc(x : float) -> float { return factor * x * x * x; }
}

struct B : IInterface
{
    var factor1 : float;
    var factor2 : float;
    func withOffset(offset : float) -> B { return B(factor1 + offset, factor2 + offset); }
    func calc(x : float) -> float { return factor1 * x * x + factor2 * x; }
}

struct C : IInterface
{
    var factor : float;
    func withOffset(offset : float) -> C { return C(factor + offset); }
    func calc(x : float) -> float { return x; }
}

func transfer<T : IInterface>(obj : T) -> T
{
    return obj.withOffset(2.5f);
}

struct Foo<T>
{
    var a : T;
    var b : T;
}

func make<T : IInterface>(obj : T) -> Foo<T>
{
    return Foo<T>(obj, obj.withOffset(1.0f));
    // REPORT: note[E50102]: generated dynamic dispatch code
}

func calc<T : IInterface>(obj : Foo<T>, y : float) -> float
{
    return obj.a.calc(y) + obj.b.calc(y);
    // REPORT: note[E50102]: generated dynamic dispatch code
    // REPORT: note[E50102]: generated dynamic dispatch code
}

func f(id : uint, x : float) -> float
{
    var obj : IInterface;

    if (id == 0)
        obj = A(x);
    else
        obj = B(x, x + 1);

    return calc(make(obj), x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 2); // CHECK: 40
    outputBuffer[1] = f(1, 2); // CHECK: 34
}