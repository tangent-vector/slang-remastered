// Enums with non-default underlying types (uint8_t, uint16_t) are
// marshalled via their tag type. The AnyValue packing must handle
// the different storage sizes correctly for sub-32-bit tag types.

//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature int16

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

enum TinyEnum : uint8_t
{
    Off = 0,
    Low = 1,
    High = 2,
}

enum SmallEnum : uint16_t
{
    None = 0,
    Some = 100,
    Full = 200,
}

enum DefaultEnum
{
    Alpha = 1000,
    Beta = 2000,
    Gamma = 3000,
}

interface IConfig
{
    func getTiny() -> int;
    func getSmall() -> int;
    func getDefault() -> int;
    func total() -> int;
}

struct FullConfig : IConfig
{
    var tiny : TinyEnum;
    var small : SmallEnum;
    var def : DefaultEnum;

    func getTiny() -> int { return int(tiny); }
    func getSmall() -> int { return int(small); }
    func getDefault() -> int { return int(def); }
    func total() -> int { return int(tiny) + int(small) + int(def); }
}

struct MinimalConfig : IConfig
{
    var tiny : TinyEnum;

    func getTiny() -> int { return int(tiny); }
    func getSmall() -> int { return 0; }
    func getDefault() -> int { return 0; }
    func total() -> int { return int(tiny); }
}

func makeConfig(id : int) -> IConfig
{
    if (id == 0)
    {
        var c : FullConfig;
        c.tiny = TinyEnum.High;
        c.small = SmallEnum.Full;
        c.def = DefaultEnum.Gamma;
        return c;
    }
    else
    {
        var c : MinimalConfig;
        c.tiny = TinyEnum.Low;
        return c;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : int)
{
    // FullConfig: tiny=High(2), small=Full(200), def=Gamma(3000)
    var a = makeConfig(id);
    outputBuffer[0] = a.getTiny();
    // CHECK: 2
    outputBuffer[1] = a.getSmall();
    // CHECK: 200
    outputBuffer[2] = a.getDefault();
    // CHECK: 3000
    outputBuffer[3] = a.total();
    // CHECK: 3202

    // MinimalConfig: tiny=Low(1)
    var b = makeConfig(id + 1);
    outputBuffer[4] = b.getTiny();
    // CHECK: 1
    outputBuffer[5] = b.getSmall();
    // CHECK: 0
    outputBuffer[6] = b.total();
    // CHECK: 1
}
