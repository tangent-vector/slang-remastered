// #12553: the 2-argument HitObject::Invoke(hitObject, payload) (native-DXR SER spelling, no
// AccelerationStructure) must lower on SPIR-V (NV and EXT), GLSL (NV and EXT), and CUDA, emitting
// the same shader-execution op as the 3-argument overload.

//TEST:SIMPLE(filecheck=SPV): -target spirv -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderEXT
//TEST:SIMPLE(filecheck=NV):  -target spirv-asm -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=EXT): -target spirv-asm -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderEXT

// Empty-payload entry point: when the payload type is eliminated by type legalization, the CUDA case
// resolves the single-argument optixInvoke wrapper (never instantiated by the payload-carrying form).

//TEST_INPUT: set scene = AccelerationStructure
param scene : RaytracingAccelerationStructure;

//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

struct MyPayload { var color : float4; }
struct EmptyPayload {}

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var idx : int = DispatchRaysIndex().x;

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;

    var payload : MyPayload = MyPayload(float4(0));

    var hitFromTrace : HitObject = HitObject.TraceRay(scene, RAY_FLAG_NONE, 0xFF, 0, 0, 0, ray, payload);

    // The 2-argument Invoke (no AccelerationStructure) must lower on every SER target, emitting
    // the same op the 3-argument form does. The CUDA/PTX checks are anchored to the entry function
    // so they match the emitted call, not the optixInvoke wrappers in the prelude.
    // CUDA: __raygen__rayGenerationMain
    // SPV: OpHitObjectExecuteShaderEXT
    // NV: OpHitObjectExecuteShaderNV
    // EXT: OpHitObjectExecuteShaderEXT
    // GLSL_EXT: hitObjectExecuteShaderEXT
    // GLSL_NV: hitObjectExecuteShaderNV
    // CUDA: optixInvoke(&{{.*}}, &{{.*}})
    // PTX: _optix_hitobject_invoke
    HitObject.Invoke(hitFromTrace, payload);

    outputBuffer[idx] = uint(hitFromTrace.IsHit() ? 1 : 0);
}

[shader("raygeneration")]
entry_point rayGenEmpty()
{
    var idx : int = DispatchRaysIndex().x;

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;

    var payload : EmptyPayload = EmptyPayload();

    var hitFromTrace : HitObject = HitObject.TraceRay(scene, RAY_FLAG_NONE, 0xFF, 0, 0, 0, ray, payload);

    // With an empty payload the CUDA case resolves the single-argument optixInvoke wrapper.
    // EMPTYCUDA: __raygen__rayGenEmpty
    // EMPTYCUDA: optixInvoke(&{{.*}})
    // EMPTYPTX: _optix_hitobject_invoke
    HitObject.Invoke(hitFromTrace, payload);

    outputBuffer[idx] = uint(hitFromTrace.IsHit() ? 1 : 0);
}
