// Test use of unrelated generics in a dynamically dispatched generic function can be specialized.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

interface IValueGetter
{
    func get() -> float;
}

struct MyWrapper<T:IValueGetter>
{
    var getter : T;
    func getVal() -> float
    {
        return getter.get();
    }
}

interface IFoo
{
    func getIntVal(x : int) -> int;
}

[anyValueSize(16)]
interface IInterface
{
    func callGetter<T:IFoo>(foo : T) -> float;
}

struct Impl : IInterface
{
    var data : int;
    struct GetterImpl : IValueGetter { var val : float; func get() -> float{return val;} }
    func callGetter<T:IFoo>(foo : T) -> float
    {
        // We should be able to specialize `wrapper` even if it is
        // used in this dynamically dispatched method.
        var wrapper : MyWrapper<GetterImpl>;
        wrapper.getter.val = 2.0f;
        return wrapper.getVal() * float(foo.getIntVal(1));
    }
}

struct IdentityFoo : IFoo { func getIntVal(x : int) -> int { return x; } }

func test() -> float
{
    var obj : IInterface = createDynamicObject<IInterface, uint4>(3, uint4(1,2,3,4));
    var foo : IdentityFoo;
    // Call via dynamic dispatch
    return obj.callGetter(foo);
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance Impl:IInterface = 3

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    gOutputBuffer[0] = test();
}
