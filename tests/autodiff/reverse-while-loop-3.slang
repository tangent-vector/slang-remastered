//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

//TEST_INPUT:ubuffer(data=[1], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// This test isn't actually testing the output, but rather that the compiler doesn't crash upon
// encountering a specific loop pattern. ('Data' is non-differentiable here, so the expected output is 0)
//

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

struct P
{
    var terminated : bool;
    func isTerminated() -> bool { return terminated; }
    func isHit() -> bool { return !terminated; }
}

struct Data
{
    init(dataIn : float)
    {
        this.t = dataIn;
    }
    var t : float;
}

func updateData(data : Data)
{
    var data : Data = data;
    data.t = data.t * data.t;
}

[BackwardDifferentiable]
func test_simple_while(y : float, n : uint) -> float
{
    var d : Data = Data(y);
    var p : P;
    p.terminated = false;
    var i : int = int(n);

    if (p.isTerminated())
        return d.t;

    [MaxIters(4)]
    while (!p.isTerminated())
    {
        updateData(d);
        p.terminated = (i-- == 0);
        if (p.isTerminated())
            break;

        if (!p.isHit())
            break;
    }
    return d.t;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_while)(dpa, 2, 1.0f);
        outputBuffer[0] = dpa.d;
        //BUF: 0
    }
}
