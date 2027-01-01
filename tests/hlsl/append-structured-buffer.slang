//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST:SIMPLE(filecheck=CHECK): -target spirv

// To check that our counter-initialization works correctly, set the initial
// counter to 1 instead of 0
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4, counter=1):out,name=outputBuffer
param outputBuffer : AppendStructuredBuffer<int>;

//TEST_INPUT:set inBuffer = ubuffer(data=[1 2 3 4], stride=4)
param inBuffer : RWStructuredBuffer<int>;

// Make sure the bindings are correct. outputBuffer should take two slots, and inBuffer
// should be at binding 2.
// CHECK: OpDecorate %inBuffer Binding 2

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    var g : int = inBuffer[i];
    outputBuffer.Append(g);

    GroupMemoryBarrier();

    var numStructs : uint; var stride : uint;
    outputBuffer.GetDimensions(numStructs, stride);
    if(i == 0)
        outputBuffer.Append(int(numStructs));

    // BUF: type: int32_t
    // Never assigned, as we set the initial counter to 1
    // BUF: 0

    // The values from inBuffer in any order
    // BUF-DAG: 1
    // BUF-DAG: 3
    // BUF-DAG: 2
    // BUF-DAG: 4

    // The total size of the AppendStructuredBuffer (from GetDimensions)
    // BUF: 8

    // Never assigned
    // BUF: 0
    // BUF: 0
}
