// Test packing a user provided value and typeID into an existential value.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type

[anyValueSize(16)]
interface IInterface
{
    func run() -> float;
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
        result += dynamicObj.run();
    }
    gOutputBuffer[0] = result;
}

struct FloatVal : IInterface
{
    var val : float;
    func run() -> float
    {
        return val;
    }
}
interface ISomething{func g();}
struct Float4Struct : ISomething { var val : float4; func g() {} }
struct Float4Val : IInterface
{
    var val : Float4Struct;
    func run() -> float
    {
        return val.val.x + val.val.y;
    }
}
