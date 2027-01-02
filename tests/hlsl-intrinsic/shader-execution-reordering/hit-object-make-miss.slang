// hit-object-make-miss.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile sm_6_5 -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderNV


//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var idx : int = DispatchRaysIndex().x;

    var ray : RayDesc;
    ray.Origin = float3(float(idx), 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;
    // SPIRV: OpHitObjectRecordMissNV
    // GLSL: hitObjectRecordMissEXT
    var hit : HitObject = HitObject.MakeMiss(idx, ray);

    // SPIRV: OpHitObjectIsMissNV
    // GLSL: hitObjectIsMissEXT
    var r : int = int(hit.IsMiss());

    outputBuffer[idx] = uint(r);
}
