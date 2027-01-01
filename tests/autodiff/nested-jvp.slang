//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dpfloat3 = DifferentialPair<float3>;

[ForwardDerivative(pow_jvp)]
func pow_(x : float, n : float) -> float
{
    return pow<float>(x, n);
}

[ForwardDerivative(max_jvp)]
func max_(x : float, y : float) -> float
{
    return max<float>(x, y);
}

func pow_jvp(x : dpfloat, n : dpfloat) -> dpfloat
{
    return dpfloat(
        pow(x.p, n.p),
        x.d * n.p * pow(x.p, n.p-1) +
            ((n.d != 0.0) ? (n.d * pow(x.p, n.p) * log(x.p)) : 0.0));
}

func max_jvp(x : dpfloat, y : dpfloat) -> dpfloat
{
    return dpfloat(
        max(x.p, y.p),
        (x.p > y.p) ? x.d : y.d);
}


/* Fresnel Schlick example */
[ForwardDifferentiable]
func fresnel(f0 : float3, f90 : float3, cosTheta : float) -> float3
{
    return f0 + (f90 - f0) * pow_(max_(1 - cosTheta, 0.0), 5);
}

[ForwardDifferentiable]
func g(a : float, b : float, c : float) -> float
{
    return fresnel(float3(a), float3(b), 2 * c * c).y;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
     {
        var f0 : float3 = float3(0.2, 0.2, 0.2);
        var f90 : float3 = float3(0.7, 0.7, 0.7);
        var cosTheta : float = 0.5;

        var d_f0 : float3 = float3(0.1, 0.1, 0.1);
        var d_f90 : float3 = float3(0.9, 0.9, 0.9);
        var d_cosTheta : float = 1.0;

        outputBuffer[0] = __fwd_diff(fresnel)(
            dpfloat3(f0, d_f0),
            dpfloat3(f90, d_f90),
            dpfloat(cosTheta, d_cosTheta)).d.y; // Expect: -0.031250

        var a : float = 1.0;
        var b : float = -0.4;
        var c : float = 0.5;

        var da : float = -0.4;
        var db : float = -1.0;
        var dc : float = 0.2;

        outputBuffer[1] = __fwd_diff(g)(
            dpfloat(a, da),
            dpfloat(b, db),
            dpfloat(c, dc)).d;                 // Expect: -0.24375

        outputBuffer[2] = g(a, b, c);       // Expect: 0.95625

        outputBuffer[3] = __fwd_diff(g)(
            dpfloat(a, da),
            dpfloat(b, db),
            dpfloat(3.0, dc)).d;               // Expect: -0.4;
    }
}
