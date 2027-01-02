// hit-object-assign.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile glsl_460+GL_EXT_ray_tracing -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderNV


//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

// SPIRV: OpHitObjectRecordMissNV
// SPIRV: OpHitObjectIsMissNV

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var launchID : int2 = int2(DispatchRaysIndex().xy);
    var launchSize : int2 = int2(DispatchRaysDimensions().xy);

    var idx : int = int(launchID.x);

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;

    var hit : HitObject = HitObject.MakeMiss(idx, ray);

    // Let's try assigning. This should work on VK
    // because it will SSA out such there isn't an assignment in GLSL output.
    hit = HitObject.MakeMiss(idx + 1, ray);

    var r : int = int(hit.IsMiss());

    outputBuffer[idx] = uint(r);
}
