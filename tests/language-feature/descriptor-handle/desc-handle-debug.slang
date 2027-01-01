//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-feature bindless

// CHECK: type: uint
// CHECK-NEXT: 42

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

//TEST_INPUT:ubuffer(data=[42], stride=4):name=input
param input : RWStructuredBuffer<uint>.Handle;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Just read one value
    outputBuffer[0] = input[0];
}
