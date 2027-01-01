// Test using generic interface methods with dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

[anyValueSize(12)]
interface IReturnsZero
{
    func get() -> float;
}

[anyValueSize(16)]
interface IInterface
{
    associatedtype Getter : IReturnsZero;
    func createGetter() -> Getter;
}

struct Impl : IInterface
{
    var data : int;
    struct Getter : IReturnsZero
    {
        var data : bool;
        func get() -> float { if (data) return 0.0; else return 1.0;}
    }
    func createGetter() -> Getter { var g : Getter; g.data = true; return g; }
}


func test(r : IReturnsZero) -> float
{
    return r.get();
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: set gObj = new StructuredBuffer<IInterface>[new Impl{1}];
param gObj : RWStructuredBuffer<IInterface>;

//TEST_INPUT: type_conformance Impl:IInterface = 3

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : float = 0.0;
    let i = createDynamicObject<IInterface, int>(3, 0);
    var iobj : IReturnsZero = i.createGetter();
    result = test(iobj);
    gOutputBuffer[0] = result;
}
