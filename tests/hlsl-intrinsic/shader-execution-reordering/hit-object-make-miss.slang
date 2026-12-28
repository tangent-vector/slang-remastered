// hit-object-make-miss.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile sm_6_5 -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -emit-spirv-directly -capability spvShaderInvocationReorderNV


//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
RWStructuredBuffer<uint> outputBuffer;

void rayGenerationMain()
{
    int idx = DispatchRaysIndex().x;

    RayDesc ray;
    ray.Origin = float3(idx, 0, 0);
    ray.TMin = 0.01f;
    ray.Direction = float3(0, 1, 0);
    ray.TMax = 1e4f;
    // SPIRV: OpHitObjectRecordMissNV
    // GLSL: hitObjectRecordMissEXT
    HitObject hit = HitObject::MakeMiss(idx, ray);

    // SPIRV: OpHitObjectIsMissNV
    // GLSL: hitObjectIsMissEXT
    int r = int(hit.IsMiss());

    outputBuffer[idx] = r;
}
