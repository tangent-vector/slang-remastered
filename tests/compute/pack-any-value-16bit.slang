// Test anyvalue packing of 16bit types.

//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type -render-feature int16,half

[anyValueSize(32)]
interface IInterface
{
    func run() -> float;
}

struct Val : IInterface
{
    var v0 : int16_t;
    var f0 : float;
    var v1 : uint16_t;
    var v2 : float16_t;
    var v3 : half;
    var v4 : uint16_t;
    func run() -> float
    {
        return v0 + f0 + v1 + v2 + v3 + v4;
    }
}

struct UserDefinedPackedType
{
    var values : uint4[2];
}

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=gOutputBuffer
param gOutputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT: type_conformance Val:IInterface = 11

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var half_4_0 : uint = 0x4400; // 4.0f
    var half_5_0 : uint = 0x4500; // 5.0f

    var objStorage : UserDefinedPackedType;
    objStorage.values[0] = uint4(1, asuint(2.0), (3U | (half_4_0<<16)), (half_5_0 | (6<<16)));
    objStorage.values[1] = uint4(0);

    var dynamicObj : IInterface = createDynamicObject<IInterface, UserDefinedPackedType>(11, objStorage);
    var result : float = dynamicObj.run();
    gOutputBuffer[0] = result;

    var v : Val;
    v.v0 = 1;
    v.f0 = 2;
    v.v1 = 3;
    v.v2 = half(4);
    v.v3 = half(5);
    v.v4 = 6;
    var dynamicObj1 : IInterface = createDynamicObject<IInterface, Val>(11, v);
    gOutputBuffer[1] = dynamicObj1.run();

    var packed = reinterpret<UserDefinedPackedType, Val>(v);
    var unpacked = reinterpret<Val, UserDefinedPackedType>(packed);
    gOutputBuffer[2] = unpacked.run();
}
