// Test that the size of an optional interface type is the same as the existential box.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

interface IFoo
{
    func method() -> int;
}

//TEST_INPUT: type_conformance Impl1:IFoo = 0
struct Impl1 : IFoo
{
    var data : int;
    func method() -> int { return data + 1; }
}

struct MyType
{
    var foo : Optional<IFoo>;
}

func process<T>(opt : Optional<T>) -> Optional<T>
{
    return opt;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var t : MyType = MyType();
    t.foo = process(t.foo);

    // BUFFER: 100
    if (let f = t.foo)
        outputBuffer[0] = f.method();
    else
        outputBuffer[0] = 100;
}