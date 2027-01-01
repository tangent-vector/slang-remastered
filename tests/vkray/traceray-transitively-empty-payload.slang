// TraceRay needs a physical payload even when its struct has only empty fields. Compile the
// D3D hit and miss shaders independently to verify their required payload parameters are also
// preserved. The input-only hit attributes remain ordinary structs without payload qualifiers.

//TEST:SIMPLE(filecheck=SPIRV): -stage raygeneration -entry rgen -target spirv -validate-ir

param scene : RaytracingAccelerationStructure;

struct Empty
{
}

struct EmptyInner
{
    var value : Empty;
}

struct EmptyOuter
{
    var inner : EmptyInner;
}

struct HitAttributes
{
    var barycentrics : float2;
}

[shader("miss")]
entry_point missMain(payload : inout EmptyOuter)
{
}

[shader("closesthit")]
entry_point closestHitMain(payload : inout EmptyOuter, attributes : HitAttributes)
{
}

[shader("anyhit")]
entry_point anyHitMain(payload : inout EmptyOuter, attributes : HitAttributes)
{
}

[shader("raygeneration")]
entry_point rgen()
{
    var ray : RayDesc;
    ray.Origin = float3(0.0);
    ray.Direction = float3(0.0, 0.0, 1.0);
    ray.TMin = 0.0;
    ray.TMax = 1.0;

    var payload : EmptyOuter;
    TraceRay(scene, RAY_FLAG_NONE, 0xff, 0, 0, 0, ray, payload);
}

// The unchanged nested logical types disappear. D3D's required payload slots get one-uint objects.
// HLSL_CALLER: struct {{(\[raypayload\] )?}}[[carrier:[A-Za-z0-9_]+]]
// HLSL_CALLER: {
// HLSL_CALLER-NEXT: uint _slang_dummy{{.*}};
// HLSL_CALLER-NEXT: };
// HLSL_CALLER: [[carrier]] [[payload:[A-Za-z0-9_]+]];
// HLSL_CALLER: TraceRay({{.*}}, [[payload]]);
// HLSL_CALLEE: struct {{(\[raypayload\] )?}}[[carrier:[A-Za-z0-9_]+]]
// HLSL_CALLEE: {
// HLSL_CALLEE-NEXT: uint _slang_dummy{{.*}};
// HLSL_CALLEE-NEXT: };
// HLSL_CALLEE: void missMain(inout [[carrier]] {{[A-Za-z0-9_]+}})
// HLSL_HIT: struct {{(\[raypayload\] )?}}[[carrier:[A-Za-z0-9_]+]]
// HLSL_HIT: {
// HLSL_HIT-NEXT: uint _slang_dummy{{.*}};
// HLSL_HIT-NEXT: };
// HLSL_HIT: struct HitAttributes
// HLSL_HIT: {
// HLSL_HIT-NEXT: float2 barycentrics{{[A-Za-z0-9_]*}};
// HLSL_HIT-NEXT: };
// HLSL_HIT: void {{closestHitMain|anyHitMain}}(inout [[carrier]] {{[A-Za-z0-9_]+}}, HitAttributes{{[A-Za-z0-9_]*}} {{[A-Za-z0-9_]+}})
// DXIL: define void @

// SPIRV: %[[payload:[0-9A-Za-z_]+]] = OpVariable %{{[0-9A-Za-z_]+}} RayPayloadKHR
// SPIRV: OpTraceRayKHR {{.*}} %[[payload]]
// GLSL-DAG: rayPayloadEXT
// GLSL: traceRayEXT(
