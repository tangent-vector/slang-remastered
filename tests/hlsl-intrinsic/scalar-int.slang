//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var idx : int = int(dispatchThreadID.x);

    var ti : int = 0;

    ti += max(2, idx);
    ti += min(idx, 1);
    ti += abs(idx - 2);
    ti += (idx * 3) % 5;

    ti += clamp(idx * 10, 11, 23);

    outputBuffer[idx] = ti;
}
