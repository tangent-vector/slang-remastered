//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -g0

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBufferPrimal
param outputBufferPrimal : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[1 2 3 4], stride=4):name=gradBuffer
param gradBuffer : RWStructuredBuffer<float>;

struct BufferWithGrad
{
    var primal : RWStructuredBuffer<float>;
    var grad : RWStructuredBuffer<float>;

    [Differentiable]
    func add(value : float) { primal[0] = primal[0] + detach(value); }

    [PrimalSubstituteOf(add)] [Differentiable]
    func add_subst(value : float)
    {
    }

    [BackwardDerivativeOf(add_subst)]
    func add_bwd(d : inout DifferentialPair<float>)
    {
        d = diffPair(d.p, grad[0]);
    }
}

[Differentiable]
func diffCall(result : BufferWithGrad)
{
    result.add(1.0f);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var bg : BufferWithGrad = BufferWithGrad(outputBufferPrimal, gradBuffer);
    diffCall(bg);
    bwd_diff(diffCall)(bg);

    // CHECK: type: float
    // CHECK-NEXT: 1.0
    // CHECK-NEXT: 0.0
}
