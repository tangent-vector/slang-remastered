//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-entry computeMain

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct DefaultData : IDefaultInitializable
{
    static @Compile let val : int2 = int2(0, 1);
    var size : float2;
    var scale : float;
    var bias : float;
}

extension DefaultData
{
    func someGet() -> int { return val.x; }
}

func loadDefaultData(noInit : DefaultData) -> int
{
    outputBuffer[1] = 1;
    return noInit.someGet();
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var noInit : DefaultData;
    outputBuffer[0] = true
        && loadDefaultData(noInit) == 0;
        
    // BUF: 1
    // BUF-NEXT: 1
}
