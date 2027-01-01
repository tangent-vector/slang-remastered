//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

extension float2x2
{
    func sum() -> float { return this[0][0] + this[1][1]; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride = 4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : float2x2 = float2x2(1,2,3,4);
    // CHECK: 5
    outputBuffer[0] = v.sum();
}