//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;


[BackwardDifferentiable]
[PreferRecompute]
func compute(x : float, y : float) -> float
{
    return x * y;
}

[BackwardDifferentiable]
[ForceInline]
func infinitesimal(x : float) -> float
{
    return x - detach(x);
}


// Test that computeLoop's intermediates have no arrays sitting
// around (must not cache the outvar from 'compute()')
// The CHK checks below verify the exact checkpoint contents.

[PreferRecompute]
[BackwardDifferentiable]
[ForceInline]
func infinitesimal(x : float3) -> float3
{
    return x - detach(x);
}

//CHK-DAG: note: checkpointing context of 16 bytes associated with: 'computeLoop'
[BackwardDifferentiable]
[PreferRecompute]
func computeLoop(y : float) -> float3
{
    //CHK-DAG: 4 bytes (float)
    var w : float = 0;

    //CHK-DAG: 12 bytes (Vector<float, 3> )
    var w3 : float3 = float3(0, 0, 0);

    for (var i : int = 0; i < 8; i++)
    {
        var k : float = compute(float(i), y);
        var g : float = select(k > 0.0, k, 0.0);
        w += g;
        w3 += float3(g) * y;
    }

    var p = (w3 / float3(w));
    return infinitesimal(p);
}

[BackwardDifferentiable]
func test_simple_loop(y : float) -> float
{
    var x : float3 = computeLoop(y);
    return y + x.x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 1.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 0.5f);
        outputBuffer[1] = dpa.d; // Expect: 2.0
    }

    outputBuffer[2] = computeLoop(1.0).x;
}

//CHK-NOT: note