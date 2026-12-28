// hit-object-make-nop.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile sm_6_5 -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -emit-spirv-directly -capability spvShaderInvocationReorderNV


//TEST_INPUT:set outputBuffer = out ubuffer(data=[0, 0, 0, 0], stride=4)
RWStructuredBuffer<uint> outputBuffer;

void rayGenerationMain()
{
    int2 launchID = int2(DispatchRaysIndex().xy);
    int2 launchSize = int2(DispatchRaysDimensions().xy);

    int idx = launchID.x;

    // SPIRV: OpHitObjectRecordEmptyNV
    // GLSL: hitObjectRecordEmptyEXT
    HitObject hit = HitObject::MakeNop();

    // GLSL: hitObjectIsEmptyEXT
    outputBuffer[idx] = uint(hit.IsNop());
}
