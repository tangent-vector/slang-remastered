//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -g0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//
// This test verifies that recomputation occurs even if a function is accessed through multiple call sites, potentially
// with different form (i.e. it may be untranslated at one call-site, and translated by the time it is encountered at another call-site).
//

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

public enum TonemapMode
{
    Reinhard,
    Karis,
}

[Differentiable]
public func tonemap_forward(x : float3, mode : TonemapMode, max_val : float = 1.0f) -> float3
{
    var tmp_x : float3 = max(x, float3(0.0f));
    var colour : float3;

    switch (mode) {
        case TonemapMode.Reinhard:
            colour = tmp_x * rcp(1.0f + tmp_x);
            break;
        case TonemapMode.Karis:
            colour = tmp_x * rcp(1.0f + max(max(tmp_x.r, tmp_x.g), tmp_x.b));
            break;
        default:
            colour = tmp_x;
    }

    return clamp(colour, 0.0, max_val);
}


[BackwardDifferentiable]
func g(x : float) -> float
{
    return tonemap_forward(float3(x), TonemapMode.Karis).r;
}

[BackwardDifferentiable]
func f(p : int, x : float) -> float
{
    var y : float = g(x);
    if (p == 0)
        // Test that complex functions get recomputed
        y = tonemap_forward(float3(x), TonemapMode.Reinhard).r;

    return y * y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var dpa : dpfloat = dpfloat(0.5, 0.0);

    bwd_diff(g)(dpa, 1.0f);
    outputBuffer[0] = dpa.d; // CHECK: 0.444444

    var dpb : dpfloat = dpfloat(0.5, 0.0);

    bwd_diff(f)(0, dpb, 1.0f);
    outputBuffer[1] = dpb.d; // CHECK: 0.296296
}

// CHK: note: no checkpoint contexts to report