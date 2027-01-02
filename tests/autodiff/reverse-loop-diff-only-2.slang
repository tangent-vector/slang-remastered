//TEST:COMPARE_COMPUTE(targets=all):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

typealias dpfloat = DifferentialPair<float>;
typealias dfloat = float.Differential;

[BackwardDifferentiable]
[PreferRecompute]
func compute(x : float, y : float, k : out float) -> float
{
    k = y * 2;
    return x * y;
}

[BackwardDifferentiable]
[ForceInline]
func infinitesimal(x : float) -> float
{
    return x - detach(x);
}

// Test that computeLoop compiles to just return 0.
// CHECK: float computeLoop{{[_0-9]*}}(float y{{[_0-9]*}})
// CHECK-NOT: for{{.*}}
// CHECK: return 0

// Test that computeLoop's intermediates have no float sitting
// around (must not cache the outvar from 'compute()')
//

[BackwardDifferentiable]
[PreferRecompute]
func computeLoop(y : float) -> float
{
    var w : float = 0;

    for (var i : int = 0; i < 8; i++)
    {
        var k : float = float(0.0f);
        w += compute(float(i), y, k);
        w += k * k;
    }

    return w - detach(w);
}

// Since computeLoop is recomputed, test_simple_loop should have nothing to store
// therefore we check that there is no intermediate context type generated for test_simple_loop.
//
// REPORT-DAG: note: no checkpoint contexts to report
//
[BackwardDifferentiable]
func test_simple_loop(y : float) -> float
{
    var x : float = computeLoop(y);
    return y + x;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    {
        var dpa : dpfloat = dpfloat(1.0, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 1.0f);
        outputBuffer[0] = dpa.d; // Expect: 29.0
    }

    {
        var dpa : dpfloat = dpfloat(0.4, 0.0);

        __bwd_diff(test_simple_loop)(dpa, 0.5f);
        outputBuffer[1] = dpa.d; // Expect: 14.5
    }

    outputBuffer[2] = computeLoop(1.0);
}
