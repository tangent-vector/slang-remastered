//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

extension float3
{
    func sum() -> float { return this.x + this.y + this.z; }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride = 4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var v : float3 = float3(1, 2, 3);
    // CHECK: 6
    outputBuffer[0] = v.sum();
}