//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

// outputBuffer is defined in IBSDF.slang
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer

import MaterialSystem;
import DiffuseMaterial;
import DiffuseMaterialInstance;
import GlossyMaterial;
import GlossyMaterialInstance;

//TEST_INPUT: type_conformance DiffuseMaterial:IMaterial = 0
//TEST_INPUT: type_conformance GlossyMaterial:IMaterial = 1

[Differentiable]
func evalBSDF(type : int) -> float3
{
    var wi : float3 = normalize(float3(0.5, 0.2, 0.8));
    var wo : float3 = normalize(float3(-0.1, -0.3, 0.9));

    var material : IMaterial = createMaterialClassConformance(type, float3(0.9f, 0.6f, 0.2f));
    let mi = material.setupMaterialInstance();
    var f : float3 = mi.eval(wi, wo);
    return f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    __bwd_diff(evalBSDF)(0, float3(1.0f));
    __bwd_diff(evalBSDF)(1, float3(1.0f));
}
