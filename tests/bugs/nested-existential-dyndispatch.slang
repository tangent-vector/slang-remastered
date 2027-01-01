//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

interface IFoo
{
    func sample() -> float;
}

//TEST_INPUT: type_conformance Bar:IBar = 0
[anyValueSize(64)]
interface IBar
{
    func sample() -> float;
}

//TEST_INPUT: type_conformance Foo:IFoo = 0
struct Foo : IFoo
{
    var albedo : float3;
    func sample() -> float
    {
        return albedo.x;
    }
}

struct Bar : IBar
{
    var foo : IFoo;
    func sample() -> float
    {
        return foo.sample();
    }
}

struct AnyVal
{
    var data : uint[16];
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var index : int = dispatchThreadID.x;

    var f : Foo;
    f.albedo = float3(1.0);
    var bar : Bar;
    bar.foo = f;

    var data : AnyVal = reinterpret<AnyVal>(bar);
    var dynBar : IBar = createDynamicObject<IBar>(0, data);

    outputBuffer[index] = dynBar.sample();
}
