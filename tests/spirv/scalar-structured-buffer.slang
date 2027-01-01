//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):

func getData<L:IBufferDataLayout>(p : StructuredBuffer<float3, L>, index : int) -> float
{
    return p[index].x;
}

// GLSL: layout({{.*}}scalar{{.*}})

//TEST_INPUT:set scalarBuffer = ubuffer(data=[1 2 3 4 5 6], stride=12)
param scalarBuffer : StructuredBuffer<float3, ScalarDataLayout>;
//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0 0 0], stride=12)
param outputBuffer : RWStructuredBuffer<float3, ScalarDataLayout>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 1
    // CHECK: 1
    // CHECK: 1
    // CHECK: 4
    // CHECK: 4
    // CHECK: 4
    outputBuffer[0] = float3(getData(scalarBuffer, 0));
    outputBuffer[1] = float3(getData(scalarBuffer, 1));
}
