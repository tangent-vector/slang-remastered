//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):
//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

func reduce<let Clustering : int, let DupTest : int = 1>( a : int) -> int
{
    var a : int = a;
    if (Clustering != 0)
    {
        a = a + a;
    }
    if (DupTest != 0)
    {
        a *= a;
    }
    return a;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var index : int = int(dispatchThreadID.x);

    var r : int = reduce<1>(index);

    // CHECK: 0
    // CHECK: 4
    // CHECK: 10
    // CHECK: 24
	outputBuffer[index] = r;
}
