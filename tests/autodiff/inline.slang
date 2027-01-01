//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUFFER):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

// CHECK-NOT: void mySqr{{.*}}(

// Test that calls to a ForceInline function stil get correct custom derivative.
[BackwardDerivative(bwd_mySqr)]
[ForceInline]
func mySqr(x : float, y : out float)
{
    y = x * x;
}

func bwd_mySqr(dpx : inout DifferentialPair<float>, dy : float.Differential)
{
    dpx = DifferentialPair<float>(dpx.p, 1001.0);
}

[Differentiable]
func myF(x : float, y : out float)
{
    mySqr(x, y);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(2.0, 1.0);
        __bwd_diff(myF)(dpa, 1.0);
        // BUFFER: 1001.0
        outputBuffer[0] = dpa.d;

        var o : float;
        myF(1.0, o);
        outputBuffer[1] = o;
    }
}
