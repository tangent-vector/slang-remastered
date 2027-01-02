
//TEST:COMPARE_COMPUTE(targets=vk):-output-using-type
//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer

param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var vLookup : uint3 = uint3(3);
    vLookup.yx += int2(1, 2); // calling += (inout int2, int2).
    outputBuffer[dispatchThreadID.x] = int(vLookup.x); // expect 5
}
