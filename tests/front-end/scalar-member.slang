//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

extension float
{
    func sum() -> float { return this + 1; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride = 4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : float = 10.0;
    // CHECK: 11
    outputBuffer[0] = v.sum();
}