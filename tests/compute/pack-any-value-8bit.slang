// Test anyvalue packing of 8bit types.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature int16

[anyValueSize(20)]
interface IInterface
{
    func run() -> float;
}

struct Val : IInterface
{
    var v0 : int8_t;
    var v1 : uint8_t;
    var f0 : float;
    var v2 : uint16_t;
    var v3 : uint8_t;
    var v4 : uint32_t;
    var v5 : uint8_t;
    func run() -> float
    {
        return v0 + v1 + f0 + v2 + v3 + v4 + v5;
    }
}

struct UserDefinedPackedType
{
    var values : uint[5];
}

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance Val:IInterface = 11

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var objStorage : UserDefinedPackedType;
    objStorage.values[0] = 0xA5A50201;
    objStorage.values[1] = asuint(3.0f);
    objStorage.values[2] = 4u|(0xA505u<<16u);
    objStorage.values[3] = 6;
    objStorage.values[4] = 7;

    var dynamicObj : IInterface = createDynamicObject<IInterface, UserDefinedPackedType>(11, objStorage);
    var result : float = dynamicObj.run();
    gOutputBuffer[0] = result;

    var v : Val;
    v.v0 = 1;
    v.v1 = 2;
    v.f0 = 3;
    v.v2 = 4;
    v.v3 = 5;
    v.v4 = 6;
    v.v5 = 7;

    var dynamicObj1 : IInterface = createDynamicObject<IInterface, Val>(11, v);
    gOutputBuffer[1] = dynamicObj1.run();

    var packed = reinterpret<UserDefinedPackedType, Val>(v);
    var unpacked = reinterpret<Val, UserDefinedPackedType>(packed);
    gOutputBuffer[2] = unpacked.run();
}

