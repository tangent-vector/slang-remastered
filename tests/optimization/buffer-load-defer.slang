//TEST:SIMPLE(filecheck=SPV): -target spirv

struct Bottom
{
    var bigArray : float[1024];
    func bottomGetValue(index : int) -> float { return bigArray[index]; }
}

struct Middle
{
    var bottom : Bottom;
    func middleGetValue(index : int) -> float { return bottom.bottomGetValue(index); }
}

struct Top
{
    var middle : Middle;
    func topGetValue(index : int) -> float { return middle.middleGetValue(index); }
}

struct Root
{
    var top : Top;
}

param cb : ConstantBuffer<Root>;

param outputBuffer : RWStructuredBuffer<float>;

// SPV: OpEntryPoint
// SPV-NOT: OpCompositeConstruct

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = cb.top.topGetValue(0);
}
