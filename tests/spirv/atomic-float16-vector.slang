//TEST:SIMPLE(filecheck=CHECK):-target spirv -entry computeMain -stage compute

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):name=workBuffer
param workBuffer : RWStructuredBuffer<half2>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var originalValue : half2;
    
    // Direct atomic operation on half2 should trigger the SPV_NV_shader_atomic_fp16_vector extension
    originalValue = __atomic_add(workBuffer[0], half2(1.0h, 2.0h));
    
    outputBuffer[0] = float(originalValue.x);
    outputBuffer[1] = float(originalValue.y);
}

// CHECK: OpCapability AtomicFloat16VectorNV
// CHECK: OpExtension "SPV_NV_shader_atomic_fp16_vector"
