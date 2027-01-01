// Test using generic interface methods with dynamic dispatch.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

interface IReturnsZero
{
    func get() -> float;
}

[anyValueSize(16)]
interface IInterface
{
    func run<Z:IReturnsZero>() -> float;
}

struct UserDefinedPackedType
{
    var val : float3;
    var flags : uint;
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: set gObj = new StructuredBuffer<UserDefinedPackedType>[new UserDefinedPackedType{[1.0, 2.0, 3.0], 3}, new UserDefinedPackedType{[2.0, 3.0, 4.0], 4}];
param gObj : RWStructuredBuffer<UserDefinedPackedType>;

//TEST_INPUT: type_conformance FloatVal:IInterface = 3
//TEST_INPUT: type_conformance Float4Val:IInterface = 4

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var result : float = 0.0;
    for (var i : int = 0; i < 2; i++)
    {
        var rawObj = gObj.Load(i);
        var dynamicObj : IInterface = createDynamicObject<IInterface, UserDefinedPackedType>(rawObj.flags, rawObj);
        result += dynamicObj.run<ReturnsZero>();
    }
    gOutputBuffer[0] = result;
}

struct ReturnsZero : IReturnsZero
{
    func get() -> float { return 0.0; }
}
struct FloatVal : IInterface
{
    var val : float;
    func run<Z:IReturnsZero>() -> float
    {
        var z : Z = Z();
        return val + z.get();
    }
}
struct Float4Struct { var val : float4; }
struct Float4Val : IInterface
{
    var val : Float4Struct;
    func run<Z:IReturnsZero>() -> float
    {
        var z : Z = Z();
        return val.val.x + val.val.y + z.get();
    }
}
