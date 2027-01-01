//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=RESULT): -output-using-type -xslang -Wno-40021

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer

[Differentiable]
func testFunction<T : __BuiltinFloatingPointType, let N : int>(value : vector<T, N>) -> vector<T, N>
{
    return value * value;
}

[Differentiable]
func testFunction<T : IFloat>(value : T) -> T
{
    return value * value;
}

[ForwardDerivativeOf(testFunction)]
func testFunctionForward<T : __BuiltinFloatingPointType, let N : int>(
    value : DifferentialPair<vector<T, N>>) -> DifferentialPair<vector<T, N>>
{
    // Use an intentionally incorrect factor so the emitted code proves that this custom
    // derivative was selected instead of an automatically generated derivative.
    return diffPair(
        testFunction(value.p),
        T(3.0) * value.p * value.d);
}

[ForwardDifferentiable]
func callTestFunction(value : float3) -> float3
{
    return testFunction(value);
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let result = fwd_diff(callTestFunction)(
        diffPair(float3(2.0), float3(1.0)));
    outputBuffer[0] = result.d.x;
}

// CHECK: testFunctionForward
// CHECK: 3.0f
// CHECK: testFunctionForward
// RESULT: 6.0
