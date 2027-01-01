//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Test that we can use `where` clause to constrain generic type parameters.

func process<T, let N : int>(v : vector<T, N>) -> T where T : IFloat
{
    return v[0];
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var a : float = 1.0;
    outputBuffer[0] = process(a);
    // CHECK: 1.0
}
