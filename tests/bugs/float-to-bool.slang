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
    outputBuffer[0] = bv.x;
    outputBuffer[1] = bv.y;
    outputBuffer[2] = bv.z;
    outputBuffer[3] = bv.w;
    var b : bool = inputBuffer[0].y;
    outputBuffer[4] = b;
}

// CHECK: 0
// CHECK: 1
// CHECK: 1
// CHECK: 1
// CHECK: 1