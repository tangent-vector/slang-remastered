// glsl-static-const-array.slang

//TEST:COMPARE_COMPUTE(targets=all):

@Compile let gData : int[4] = int[4](0xA, 0xB, 0xC, 0xD,);

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name gBuffer
param gBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    gBuffer[tid.x] = gData[tid.x];
}
