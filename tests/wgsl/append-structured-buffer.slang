//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:set inBuffer = ubuffer(data=[1 2 3 4], stride=4)
param inBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4, counter=0):out,name=outputBuffer
param outputBuffer : AppendStructuredBuffer<int>;

// WGSL: array<atomic<i32>>
// WGSL: atomicAdd

// BUF: type: int32_t
// BUF-DAG: 1
// BUF-DAG: 2
// BUF-DAG: 3
// BUF-DAG: 4
// BUF: 0
// BUF: 0
// BUF: 0
// BUF: 0

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("GroupIndex")] i : uint)
{
    outputBuffer.Append(inBuffer[i]);
}
