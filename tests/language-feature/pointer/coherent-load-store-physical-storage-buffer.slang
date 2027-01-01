//TEST:SIMPLE(filecheck=SPIRV):-stage compute -entry computeMain -target spirv -capability vk_mem_model
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -capability vk_mem_model

// Ensure SPIRV emits coherent operations here
// SPIRV: MakePointerVisible
// SPIRV: MakePointerAvailable

// CHECK: 2

//TEST_INPUT:ubuffer(data=[1 2 3], stride=4):name=inputBuffer
param inputBuffer : int*;

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : int*;

[shader("compute")]
[numthreads(32, 1, 1)]
entry_point computeMain()
{
    var ptrIn : Ptr<int> = inputBuffer;
    var secondPtrIn : Ptr<int> = ptrIn;
    var ptrOut : Ptr<int> = outputBuffer;
    storeCoherent<4, MemoryScope.Device>(ptrOut, loadCoherent<4, MemoryScope.Device>(__getAddress(secondPtrIn[1])));
}
