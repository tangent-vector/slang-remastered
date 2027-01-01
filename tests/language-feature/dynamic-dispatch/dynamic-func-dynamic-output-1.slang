//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo
{
    func calc(x : float) -> float;
}

interface IFactory
{
    func create() -> IFoo;
}

struct AFoo : IFoo
{
    func calc(x : float) -> float { return x * x * x; }
}

struct A : IFactory
{
    func create() -> IFoo { return AFoo(); }
}

struct B : IFactory, IFoo
{
    func calc(x : float) -> float { return x * x; }
    func create() -> IFoo { return this; }
}

struct CFoo : IFoo
{
    func calc(x : float) -> float { return x; }
}

struct C : IFactory
{
    func create() -> IFoo { return CFoo(); }
}

func getFactory(id : uint, x : float) -> IFactory
{
    if (id == 0)
        return A();
    else
        return B();
}

func calc(obj : IFoo, y : float) -> float
{
    return obj.calc(y);
    // REPORT: note[E50102]: generated dynamic dispatch code
}

func f(id : uint, x : float) -> float
{
    var obj : IFactory = getFactory(id, x);
    var foo : IFoo = obj.create();
    return calc(foo, x);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    outputBuffer[0] = f(0, 2); // CHECK: 8
    outputBuffer[1] = f(1, 2); // CHECK: 4
}