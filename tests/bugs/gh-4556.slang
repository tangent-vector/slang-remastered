//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type
//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry computeMain -stage compute

//TEST_INPUT:ubuffer(data=[0.0 0.0 0.0 0.0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//SPIRV-NOT: Validation of generated SPIR-V failed
//SPIRV: OpEntryPoint GLCompute

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    var a : float3x4 = float3x4(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12);
    var b : double3x4 = double3x4(a);

    // CHECK: 1.000000
    outputBuffer[0] = float(b[0][0]);
    // CHECK: 2.000000
    outputBuffer[1] = float(b[0][1]);

    // CHECK: 7.000000
    outputBuffer[2] = float(b[1][2]);

    // CHECK: 12.000000
    outputBuffer[3] = float(b[2][3]);
}
