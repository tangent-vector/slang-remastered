// hit-object-make-nop.slang

//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -profile sm_6_5 -line-directive-mode none -capability spvShaderInvocationReorderNV
//TEST:SIMPLE(filecheck=SPIRV): -target spirv -entry rayGenerationMain -stage raygeneration -capability spvShaderInvocationReorderNV


//TEST_INPUT:set outputBuffer = out ubuffer(data=[0, 0, 0, 0], stride=4)
param outputBuffer : RWStructuredBuffer<uint>;

[shader("raygeneration")]
entry_point rayGenerationMain()
{
    var launchID : int2 = int2(DispatchRaysIndex().xy);
    var launchSize : int2 = int2(DispatchRaysDimensions().xy);

    var idx : int = launchID.x;

    // SPIRV: OpHitObjectRecordEmptyNV
    // GLSL: hitObjectRecordEmptyEXT
    var hit : HitObject = HitObject.MakeNop();

    // GLSL: hitObjectIsEmptyEXT
    outputBuffer[idx] = uint(hit.IsNop());
}
