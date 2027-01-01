// Test for empty ray payload struct with HitObject.Invoke
// GitHub Issue: https://github.com/shader-slang/slang/issues/8590
// HLSL/DXIL and direct SPIR-V use the same one-uint physical payload representation.
// CUDA/OptiX needs no artificial payload storage. The logical RayPayload type stays unchanged.

// `nvHLSLExtns.h` is not found. The test does not define `NV_SHADER_EXTN_SLOT`, so `slang-test` does not add the NVAPI include path for DXC.
//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -entry rayGenShaderMakeQueryInvokeNOP -stage raygeneration -capability spvShaderInvocationReorderNV

[raypayload]
struct RayPayload
{
}

param sceneBVH : RaytracingAccelerationStructure;

struct Result
{
    var queryWasSuccess : int;
}

param resultBuffer : RWStructuredBuffer<Result>;

[shader("raygeneration")]
entry_point rayGenShaderMakeQueryInvokeNOP()
{
    var hitObjectNOP : HitObject = HitObject.MakeNop();
    resultBuffer[0].queryWasSuccess = hitObjectNOP.IsNop();
    var payload : RayPayload = RayPayload();
    HitObject.Invoke(sceneBVH, hitObjectNOP, payload);
}

// HLSL: struct DummyRayPayload{{[A-Za-z0-9_]*}}
// HLSL-NEXT: {
// HLSL-NEXT: uint _slang_dummy{{.*}};
// HLSL-NEXT: };
// HLSL: NvInvokeHitObject

// SPIRV: %[[uint:[A-Za-z0-9_]+]] = OpTypeInt 32 0
// SPIRV: %[[payloadType:[A-Za-z0-9_]+]] = OpTypeStruct %[[uint]]{{$}}
// SPIRV: %[[pointer:[A-Za-z0-9_]+]] = OpTypePointer RayPayloadKHR %[[payloadType]]
// SPIRV: %[[payload:[A-Za-z0-9_]+]] = OpVariable %[[pointer]] RayPayloadKHR
// SPIRV: OpHitObjectExecuteShaderNV {{.*}} %[[payload]]

// CUDA-NOT: _slang_dummy
// CUDA: optixInvoke
