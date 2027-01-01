// glsl-int-swizzle.slang

//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<int>;

func getX(v : int4) -> int { return v.x; }

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    gBuffer[tid.x] = getX((1).xxxx);
}
