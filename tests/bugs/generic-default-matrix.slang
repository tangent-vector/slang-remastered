//TEST:COMPARE_COMPUTE(targets=all):

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

struct Another<let W : int, let H : int>
{
    var values : matrix<float, W, H>;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);

    var a : Another<2, 4> = Another<2, 4>();

	outputBuffer[index] = index + int(a.values[0].x);
}

