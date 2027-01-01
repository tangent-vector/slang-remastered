// A generic method in a struct, constrained with T : IFoo, correctly
// dispatches when called with an interface-typed argument. This works
// even though free generic functions with the same constraint produce
// error 33180.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

interface IFoo
{
    func calc(x : float) -> float;
}

struct FooA : IFoo
{
    func calc(x : float) -> float { return x * 2.0; }
}

struct FooB : IFoo
{
    func calc(x : float) -> float { return x + 10.0; }
}

struct Processor
{
    var scale : float;

    func apply<T : IFoo>(obj : T, x : float) -> float
    {
        return obj.calc(x) * scale;
        // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    }
}

func makeObj(id : int) -> IFoo
{
    if (id == 0) return FooA();
    else return FooB();
}

func testGenericMethod(id : int, x : float, scale : float) -> float
{
    var obj : IFoo = makeObj(id);
    var p : Processor;
    p.scale = scale;
    return p.apply(obj, x);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // FooA: calc(5.0) * 2.0 = 10.0 * 2.0 = 20.0
    outputBuffer[0] = testGenericMethod(id, 5.0, 2.0);
    // CHECK: 20.0

    // FooB: calc(5.0) * 2.0 = 15.0 * 2.0 = 30.0
    outputBuffer[1] = testGenericMethod(id + 1, 5.0, 2.0);
    // CHECK: 30.0

    // FooA: calc(3.0) * 0.5 = 6.0 * 0.5 = 3.0
    outputBuffer[2] = testGenericMethod(id, 3.0, 0.5);
    // CHECK: 3.0

    // FooB: calc(3.0) * 0.5 = 13.0 * 0.5 = 6.5
    outputBuffer[3] = testGenericMethod(id + 1, 3.0, 0.5);
    // CHECK: 6.5
}
