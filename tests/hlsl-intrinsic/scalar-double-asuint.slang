//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    var low : uint; var high : uint;
    asuint(double(i), low, high);
    outputBuffer[i * 2] = int(low);
    outputBuffer[i * 2 + 1] = int(high);
}
