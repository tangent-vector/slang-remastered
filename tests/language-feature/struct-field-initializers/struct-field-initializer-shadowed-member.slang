//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct TextureHandle
{
    var packedData : uint32_t = 0;
    init(packedData : uint32_t) { this.packedData = packedData; }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var texHandle : TextureHandle = TextureHandle(1);
    // BUF: 1
    outputBuffer[0] = true
        && texHandle.packedData == 1
        ;
}
