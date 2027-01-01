//TEST:SIMPLE(filecheck=SPV13): -target spirv -profile spirv_1_3
//TEST:SIMPLE(filecheck=SPV): -target spirv

// Check that we are able to use OpCopyLogical to simplify loading a physical type into a local variable.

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

param cb : Middle*;

param outputBuffer : RWStructuredBuffer<float>;

// SPV: OpEntryPoint
// SPV13: OpEntryPoint
[shader("compute")]
[numthreads(1, 1, 1)]
entry_point compute_main([SystemValue("DispatchThreadID")] tid : uint3)
{
    var v : Middle = *cb;
    // SPV: OpCopyLogical
    // SPV13-NOT: OpCopyLogical
    outputBuffer[0] = v.middleGetValue(0);
    cb.bottom.bigArray[0] = 42.0;
    outputBuffer[1] = v.middleGetValue(0);

}
