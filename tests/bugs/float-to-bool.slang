//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -xslang -Wno-30081

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0 0], stride = 4)
param outputBuffer : RWStructuredBuffer<int>;

//TEST_INPUT: set inputBuffer = ubuffer(data=[0.0 0.2 1.0 1.2], stride = 4)
param inputBuffer : RWStructuredBuffer<float4>;
[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var bv : bool4 = inputBuffer[0];
    outputBuffer[0] = int(bv.x);
    outputBuffer[1] = int(bv.y);
    outputBuffer[2] = int(bv.z);
    outputBuffer[3] = int(bv.w);
    var b : bool = bool(inputBuffer[0].y);
    outputBuffer[4] = int(b);
}

// CHECK: 0
// CHECK: 1
// CHECK: 1
// CHECK: 1
// CHECK: 1