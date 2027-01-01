//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:set inBuffer = ubuffer(data=[1 2 3 4], stride=4)
param inBuffer : RWStructuredBuffer<int>;

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4, counter=0):out,name=outputBuffer
param outputBuffer : AppendStructuredBuffer<int>;

// The append counter is synthesized with an `Atomic<int>` element type, so Metal
// declares it directly as `atomic<int> device*` (no reinterpret cast) and appends
// with atomic_fetch_add.
// METAL: atomic<int> device*
// METAL: atomic_fetch_add_explicit
// METAL: AppendStructuredBuffer_Append_0(outputBuffer_elements{{.*}}, outputBuffer_counter

// METALLIB: define void @computeMain
// METALLIB: call {{.*}}.atomic.global.add.s.i32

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
