//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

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
    {
        var dp_f : DifferentialPair<float3> = __fwd_diff(evalBSDF)(0);

        outputBuffer[0] = dp_f.d[0];
        outputBuffer[1] = dp_f.d[1];
        outputBuffer[2] = dp_f.d[2];
    }

    {
        var dp_f : DifferentialPair<float3> = __fwd_diff(evalBSDF)(1);

        outputBuffer[3] = dp_f.d[0];
        outputBuffer[4] = dp_f.d[1];
        outputBuffer[5] = dp_f.d[2];
    }

    {
        var dp_f : DifferentialPair<float3> = __fwd_diff(evalBSDF)(2);

        outputBuffer[6] = dp_f.d[0];
        outputBuffer[7] = dp_f.d[1];
        outputBuffer[8] = dp_f.d[2];
    }
}
