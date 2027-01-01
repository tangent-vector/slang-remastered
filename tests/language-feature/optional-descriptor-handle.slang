//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=gOutput
param gOutput : RWStructuredBuffer<int>;

struct DomeLight
{
    var hdrTexture : DescriptorHandle<Texture2D<float4>>;
    var linearSampler : DescriptorHandle<SamplerState>;

    func eval(x : int) -> int { return x + 1; }
}

func getDomeLight() -> Optional<DomeLight>
{
    return none;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;

    let light = getDomeLight();
    if (light.hasValue == false)
        gOutput[tid] = 1;
    else
        gOutput[tid] = 0;
}

// CHECK: 1
