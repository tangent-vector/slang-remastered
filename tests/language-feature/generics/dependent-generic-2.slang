//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can infer a generic type parameter from the base type of a dependent generic argument.

interface IFoo : IDefaultInitializable
{
    func get() -> int;
}

struct Foo : IFoo
{
    func get() -> int
    {
        return 1;
    }
}

interface IBar<T : IFoo>
{
    func getVal() -> int;
}

struct Bar<T : IFoo> : IBar<T>
{
    func getVal() -> int
    {
        var t : T = T();
        return t.get();
    }
}

func test<T:IFoo, B : IBar<T>>(b : B) -> int
{
    return b.getVal();
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var obj2 : Bar<Foo>;
    let result = test(obj2);

    // CHECK: 1
    outputBuffer[0] = result;
}
