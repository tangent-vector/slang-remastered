//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for feeding block-local witness tables synthesized by autodiff to
// `IRBuilder::getSet`, which requires global operands. Existential-table collection must keep only
// module-scope conformances.

[anyValueSize(16)]
interface ISensor<Real : IFloat> : IDifferentiable
{
    [Differentiable] func splat(p : Real) -> Real;
}

struct Perspective<Real : IFloat> : ISensor<Real>, IDifferentiable
{
    var focal : Real;
    [Differentiable] func splat(p : Real) -> Real { return focal * p; }
}

// Keep the dispatch dynamic.
struct Ortho<Real : IFloat> : ISensor<Real>, IDifferentiable
{
    var scale : Real;
    [Differentiable] func splat(p : Real) -> Real { return scale + p; }
}

//TEST_INPUT: type_conformance Perspective<float>:ISensor<float> = 0
//TEST_INPUT: type_conformance Ortho<float>:ISensor<float> = 1

//TEST_INPUT: set sensors = ubuffer(data=[0 0 0 0 1077936128 0 0 0], stride=4)
param sensors : StructuredBuffer<ISensor<float>>;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[Differentiable]
func project(sensor : ISensor<float>, p : float) -> float
{
    return sensor.splat(p);
}

[Differentiable]
func compute(i : int, p : float) -> float
{
    var s : ISensor<float> = sensors[i];
    return project(s, p);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var dpp = diffPair(2.0f);
    bwd_diff(compute)(0, dpp, 1.0);
    // d/dp [ focal * p ] = focal = 3.0
    // CHECK: 3.0
    outputBuffer[tid.x] = dpp.d;
}
