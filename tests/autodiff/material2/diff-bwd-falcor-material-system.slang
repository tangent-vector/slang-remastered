//TEST:COMPARE_COMPUTE(targets=all):-output-using-type -g0

// outputBuffer is defined in IBSDF.slang
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer

import MaterialSystem;
import DiffuseMaterial;
import DiffuseMaterialInstance;
import GlossyMaterial;
import GlossyMaterialInstance;
import MxLayeredMaterial;
import MxLayeredMaterialInstance;

//TEST_INPUT: type_conformance DiffuseMaterial:IMaterial = 0
//TEST_INPUT: type_conformance GlossyMaterial:IMaterial = 1
//TEST_INPUT: type_conformance MxLayeredMaterial:IMaterial = 2

[BackwardDifferentiable]
func evalBSDF(type : int) -> float3
{
    var wi : float3 = normalize(float3(0.5, 0.2, 0.8));
    var wo : float3 = normalize(float3(-0.1, -0.3, 0.9));

    var material : IMaterial = createMaterialClassConformance(type, float3(0.9f, 0.6f, 0.2f));
    var miData : MaterialInstanceData;
    let mi = material.setupMaterialInstance(miData);
    var f : float3 = mi.eval(miData, wi, wo);
    return f;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    __bwd_diff(evalBSDF)(0, float3(1.0f));
    __bwd_diff(evalBSDF)(1, float3(1.0f));
    __bwd_diff(evalBSDF)(2, float3(1.0f));
}
