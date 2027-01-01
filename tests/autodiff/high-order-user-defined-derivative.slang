//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0.0 1.0 2.0 3.0], stride=4):name=endpointBuffer
param endpointBuffer : RWStructuredBuffer<float>;

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=endpointDifferentialBuffer
param endpointDifferentialBuffer : RWStructuredBuffer<float>;

struct LineSegment : IDifferentiable
{
    var x0 : float;
    var x1 : float;

    [BackwardDifferentiable]
    init(_x0 : float, _x1 : float)
    {
        x0 = _x0;
        x1 = _x1;
    }
}

[BackwardDerivative(d_loadLineSegment)]
[ForwardDerivative(fwd_loadLineSegment)]
func loadLineSegment(id : uint) -> LineSegment
{
    return LineSegment(endpointBuffer[id * 2], endpointBuffer[id * 2 + 1]);
}

[BackwardDerivative(d_fwd_loadLineSegment)]
func fwd_loadLineSegment(id : uint) -> DifferentialPair<LineSegment>
{
    return DifferentialPair<LineSegment>(loadLineSegment(id), LineSegment.dzero());
}

func d_loadLineSegment(id : uint, d_ls : LineSegment.Differential)
{
    endpointDifferentialBuffer[id * 2] += d_ls.x0;
    endpointDifferentialBuffer[id * 2 + 1] += d_ls.x1;
}

func d_fwd_loadLineSegment(id : uint, dp_ls : DifferentialPair<LineSegment>.Differential)
{
    endpointDifferentialBuffer[id * 2] += dp_ls.p.x0;
    endpointDifferentialBuffer[id * 2 + 1] += dp_ls.p.x1;
}

[BackwardDifferentiable]
func something() -> float
{
    var ls : LineSegment = __fwd_diff(loadLineSegment)(1).p;
    return ls.x0 + ls.x1;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var ls : LineSegment = __fwd_diff(loadLineSegment)(0).p;
        outputBuffer[0] = ls.x0; // Expect: 0
        outputBuffer[1] = ls.x1; // Expect: 1
    }

    {
        var d_ls : LineSegment.Differential = __fwd_diff(loadLineSegment)(0).d;
        outputBuffer[2] = d_ls.x1; // Expect: 0
    }

    {
        // Expect: 2.0 in endpointDifferentialBuffer[2]
        // Expect: 2.0 in endpointDifferentialBuffer[3]
        __bwd_diff(something)(2.0);
    }
}