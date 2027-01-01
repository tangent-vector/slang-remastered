// atomic-float-byte-address-buffer-cross.slang

//TEST:SIMPLE(filecheck=CHECK_SPV): -profile cs_6_5 -entry computeMain -target spirv-assembly
// We can't do this test, because it relies on nvAPI

param outputBuffer : RWByteAddressBuffer;

param anotherBuffer : RWStructuredBuffer<float>;

// CHECK_SPV: OpAtomicFAddEXT
// CHECK_SPV: OpAtomicFAddEXT
// CHECK_GLSL: atomicAdd
// CHECK_GLSL: atomicAdd
// CHECK_HLSL: NvInterlockedAddFp32
// CHECK_HLSL: NvInterlockedAddFp32

[shader("compute")]
[numthreads(16, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var tid : uint = dispatchThreadID.x;
    var idx : int = int((tid & 3) ^ (tid >> 2)); 

    let delta : float = anotherBuffer[idx & 3];

    var previousValue : float = 0;
    outputBuffer.InterlockedAddF32((idx << 2), 1.0f, previousValue);
    
    // The sum of values in anotherBuffer should also be added
    var anotherIdx : int = int(tid >> 2);
    outputBuffer.InterlockedAddF32(anotherIdx << 2, delta);
}