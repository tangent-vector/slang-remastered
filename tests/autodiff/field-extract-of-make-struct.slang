//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// This test checks to ensure that expressions of the form FieldExtract(MakeStruct(...))
// are handled correctly in the presence of differentiation.
// Such expressions are often optimized out, and the non-differentiability of the struct
// type can be accidentally overlooked.
//

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

struct Data
{
    [PreferRecompute]
    init(tin : float)
    {
        this.t = tin;
    }
    var t : float;
}

[BackwardDifferentiable]
func test_make_struct(y : float) -> float
{
    var d : Data = Data(y);
    return d.t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        bwd_diff(test_make_struct)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 0.0
    }
}