//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

struct A : IDifferentiable
{
    var data : float[5];
}

// Check that the intermediate context of B.eval does not have any arrays.
// This will fail if the induction variable is not properly detected, or
// if the various loop restructuring passes accidentally introduce additional
// loop state.
//

// REPORT: checkpointing context of {{[0-9]+}} bytes associated with: '{{.*}}eval'
// REPORT-NOT: FixedArray<int

struct B<let TBsdfCount : int>
{
    [Differentiable]
    func eval(miData : A, wi : float3, wo : float3) -> float3
    {
        var albedo : float3;
        for (var i : uint = 0; i < 3; i++) albedo[i] = miData.data[i];

        var result : float3 = float3(1.0f);
        [ForceUnroll] for (var i : uint = 0; i < uint(TBsdfCount); i++) result *= albedo;
        return result;
    }
}

[Differentiable]
func outerEval(miData : A, wi : float3, wo : float3) -> float3
{
    var b : B<3>;
    return b.eval(miData, wi, wo);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var wi : float3 = float3(2.0, 3.0, 0);
    var wo : float3 = float3(1.0, 1.0, 0);
    var data : float[5] = float[5](1, 2, 3, 4, 5);
    var dataStruct : A = A(data);

    var val : float3 = outerEval(dataStruct, wi, wo);
    outputBuffer[0] = val.x;

    var dpwi : DifferentialPair<float3> = diffPair(wi);
    var dpwo : DifferentialPair<float3> = diffPair(wo);
    var dpdata : DifferentialPair<A> = diffPair(dataStruct);
    var dOut : float3 = float3(1.0, 0.0, 0.0);
    __bwd_diff(outerEval)(dpdata, dpwi, dpwo, dOut);

    // Write output
    outputBuffer[0] = dpdata.d.data[0];
}