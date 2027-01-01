//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;


struct SpatialVertex : IDifferentiable
{
    var x : float;
}

struct MaterialVertex
{
    var x : float;
}

//TEST_INPUT:ubuffer(data=[2.0 2.0 2.0 2.0 2.0], stride=4):name=pathVertices
param pathVertices : RWStructuredBuffer<MaterialVertex>;

[Differentiable]
func transform(p : float, m : MaterialVertex) -> SpatialVertex
{
    return SpatialVertex(p * m.x);
}

[Differentiable]
func test_simple_loop(y : float) -> float
{
    var vShade : SpatialVertex[2];
    var pathLength : int = 1;

    [ForceUnroll]
    for (var i : int = 0; i < 2; i++)
    {
        if (!(pathVertices[i].x > 1.4))
        {
            pathLength = i;
            break;
        }

        vShade[i] = transform(y, pathVertices[i]);
    }

    return vShade[0].x + vShade[1].x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpy : dpfloat = dpfloat(1.0, 1.0);

        var dpresult = fwd_diff(test_simple_loop)(dpy);
        outputBuffer[0] = pathVertices[0].x; // CHECK: 2.0
        outputBuffer[1] = dpresult.d; // CHECK: 4.0
    }
}
