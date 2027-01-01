//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature bindless

// CHECK: type: float
// CHECK-NEXT: 1.0
// CHECK-NEXT: 2.0
// CHECK-NEXT: 3.0

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[1.0 2.0 3.0], stride=4):name=input
param input : RWStructuredBuffer<float>.Handle;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    for(var i : int = 0; i < 3; i++)
        outputBuffer[i] = input[i];
}
