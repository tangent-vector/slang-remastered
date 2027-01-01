//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):

// METAL: (matrix<float,int(4),int(4)>{{.*}}(0) -

//TEST_INPUT: ubuffer(data=[0 0 0 0], stride=4):out,name output
param output : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain(@Uniform m : float4x4)
{
    // This test checks for negative zero, so we need to do a hex comparison
    // instead of a float comparison.
    // BUF-COUNT-4: 80000000
    output[0] = (-m)[0];
}
