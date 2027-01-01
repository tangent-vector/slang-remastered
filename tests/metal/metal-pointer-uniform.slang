//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):

// This reproduces the specific case that was failing where uniform pointers
// are used for buffer copy operations with array indexing targeting Metal.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

//METAL: int{{.*}}device{{ *\*}} src

// "indirect_argument" means a pointer
//METALLIB: !"int", !"src{{[^"]*}}", !"air.indirect_argument"

//TEST_INPUT: set src = ubuffer(data=[1 2 3 4 5 6 7 8],stride=4);
param src : int*;

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] threadID : uint3)
{
    let input = src[threadID.x];
    outputBuffer[threadID.x] = input;
}

//BUF:1
//BUF-NEXT:2
//BUF-NEXT:3
//BUF-NEXT:4
