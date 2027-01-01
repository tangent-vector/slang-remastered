//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDerivative(bwd_f)]
func f(x : float, y : out float)
{
    y = x * x;
}

func bwd_f(dpx : inout DifferentialPair<float>, dy : float.Differential)
{
    dpx = DifferentialPair<float>(dpx.p, 2.0 * dpx.p * dy);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var o : float;
        f(3.0, o);

        var dpa : dpfloat = dpfloat(2.0, 1.0);
        var dpo : dpfloat = dpfloat(2.0, 1.0);
        __bwd_diff(f)(dpa, o);

        outputBuffer[0] = o; // Expect: 9
        outputBuffer[1] = dpa.d; // Expect: 36
    }
}
