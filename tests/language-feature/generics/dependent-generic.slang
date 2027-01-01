//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can define a generic where one of the type parameter conforms to an generic interface parameterized on another
// type parameter.

interface IFoo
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
    func getVal(t : T) -> int;
}

struct Bar<T : IFoo> : IBar<T>
{
    func getVal(t : T) -> int
    {
        return t.get();
    }
}

func test<T:IFoo, B : IBar<T>>(b : B, t : T) -> int
{
    return b.getVal(t);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var obj1 : Foo;
    var obj2 : Bar<Foo>;
    let result = test(obj2, obj1);

    // CHECK: 1
    outputBuffer[0] = result;
}
