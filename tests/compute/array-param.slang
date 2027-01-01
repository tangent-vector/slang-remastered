//TEST:COMPARE_COMPUTE(targets=all):
//TEST:COMPARE_COMPUTE(targets=vk):


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func writeArray(a : inout float3[4])
{
    a[0] = float3(1, 1, 1);
    a[1] = float3(1, 1, 1);
    a[2] = float3(1, 1, 1);
    a[3] = float3(1, 1, 1);
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var b : float3[4];
    writeArray(b);
	outputBuffer[dispatchThreadID.x] = int(b[0].x);
}
