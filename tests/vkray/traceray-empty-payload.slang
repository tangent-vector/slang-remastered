// An unannotated TraceRay payload is recognized through the D3D-only
// ForceVarIntoRayPayloadStructTemporarily marker. Before the logical value disappears, the required
// payload slot must receive a target-valid object. Otherwise the emitted TraceRay call has only
// seven arguments. The original EmptyPayload type stays empty.

//TEST:SIMPLE(filecheck=SPIRV): -stage raygeneration -entry main -target spirv

param scene : RaytracingAccelerationStructure;

struct EmptyPayload
{
}

[shader("raygeneration")]
entry_point main()
{
    var ray : RayDesc;
    ray.Origin = float3(0.0);
    ray.Direction = float3(0.0, 0.0, 1.0);
    ray.TMin = 0.0;
    ray.TMax = 1.0;

    var payload : EmptyPayload;
    TraceRay(scene, RAY_FLAG_NONE, 0xff, 0, 0, 0, ray, payload);
}

// HLSL: struct {{(\[raypayload\] )?}}[[carrier:[A-Za-z0-9_]+]]
// HLSL-NEXT: {
// HLSL-NEXT: uint _slang_dummy{{.*}};
// HLSL-NEXT: };
// HLSL: [[carrier]] [[payload:[A-Za-z0-9_]+]];
// HLSL: TraceRay({{.*}}, [[payload]]);

// A successful DXIL compile is the end-to-end check that DXC accepts the eight-argument call.
// DXIL: define void @

// Khronos ray tracing also carries the payload through a decorated module-scope object. It must
// remain physical for both direct SPIR-V and GLSL emission.
// SPIRV: %[[uint:[A-Za-z0-9_]+]] = OpTypeInt 32 0
// SPIRV: %[[carrier:[A-Za-z0-9_]+]] = OpTypeStruct %[[uint]]{{$}}
// SPIRV: %[[pointer:[A-Za-z0-9_]+]] = OpTypePointer RayPayloadKHR %[[carrier]]
// SPIRV: %[[payload:[0-9A-Za-z_]+]] = OpVariable %[[pointer]] RayPayloadKHR
// SPIRV: OpTraceRayKHR {{.*}} %[[payload]]
// GLSL-DAG: _slang_dummy
// GLSL-DAG: rayPayloadEXT
// GLSL: traceRayEXT(
