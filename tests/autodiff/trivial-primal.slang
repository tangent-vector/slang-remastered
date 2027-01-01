//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

struct GradientBuffer
{
    var grads : StructuredBuffer<float>;

    [Differentiable]
    func write(idx : int, value : float) { /* Discard write */ }

    [BackwardDerivativeOf(write)]
    func write_bwd(idx : int, d : inout DifferentialPair<float>)
    {
        d = diffPair(d.p, grads[idx]);
    }
}

[Differentiable]
func test(dst : GradientBuffer, idx : int, v : float)
{
    dst.write(idx, v);
}

//TEST_INPUT: set grad_in = ubuffer(data=[101.0 102.0 103.0 104.0], stride=4)
param grad_in : StructuredBuffer<float>;

//TEST_INPUT: set grad_out = ubuffer(data=[0 0 0 0], stride=4)
param grad_out : RWStructuredBuffer<float>;

//TEST_INPUT: set output = out ubuffer(data=[0 0 0 0], stride=4)
param output : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain()
{
    var grads : GradientBuffer = GradientBuffer(grad_in);
    var result : DifferentialPair<float> = diffPair(1.0f);
    bwd_diff(test)(grads, 0, result);
    // CHECK: 101.0
    output[0] = result.d; // Should return grad_in[0], but returns 0.0f instead
}