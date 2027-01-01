//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

interface IFoo
{
    func get() -> float;
}

extension<FooType : IFoo> FooType {
    func load() -> float
    {
        return get();
    }
}

struct Foo : IFoo
{
    var buffer : RWStructuredBuffer<float>;
    var dummy : int;

    func get() -> float { return buffer[0]; }
}

func bugTest(t : IFoo) -> float
{
    return t.load();
}

//TEST_INPUT: set input = new Foo { ubuffer(data=[1.0 0 0 0], stride=4), 0 }
param input : ConstantBuffer<Foo>;

//TEST_INPUT: set output = out ubuffer(data=[0], stride=4)
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 1.0
    output[0] = bugTest(input);
}
