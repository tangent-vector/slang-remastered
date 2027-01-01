// spirv-instruction.slang
//TEST:COMPARE_COMPUTE(targets=vk):

// Test using a spirv op. 128 is SpvOpIAdd

[vk.spirv_instruction(128)]
func add(a : uint, b : uint) -> uint;

//TEST_INPUT:set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(4,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var threadId : uint = dispatchThreadID.x;
    resultBuffer[threadId] = add(threadId, threadId);
}
