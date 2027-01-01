//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):

// Test a pointer to a struct with a trailing unsized array.

struct MeshStorage {
    var foo : int;
    var QuadData : uint64_t[];
}

//TEST_INPUT: set pStorage = ubuffer(data=[1 2 3 4 5 6 7 8],stride=4);
param pStorage : MeshStorage*;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0],stride=4);
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    // CHECK: 5
    // CHECK: 6
    // CHECK: 1
    outputBuffer[0] = int((pStorage.QuadData[1]&0xFFFFFFFF));
    outputBuffer[1] = int((pStorage.QuadData[1]>>32));
    outputBuffer[2] = pStorage.foo;
}