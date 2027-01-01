//TEST:SIMPLE: -target spirv -entry computeMain -stage compute -experimental-feature -o differentiable-module.hlsl

import slang.numerics.differentiable;

param outputBuffer : RWStructuredBuffer<float4>;

[Differentiable]
func differentiableSine<T : IDifferentiableTrigonometricFunctions>(value : T) -> T
{
    return sin(value);
}

[Differentiable]
func scalarSine(value : float) -> float
{
    return differentiableSine(value);
}

[Differentiable]
func vectorSine(value : float3) -> float3
{
    return differentiableSine(value);
}

func addToSelf<T : IAdditive>(value : T) -> T
{
    return value + value;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    let scalarResult = fwd_diff(scalarSine)(diffPair(1.0, 1.0));
    let vectorResult = fwd_diff(vectorSine)(diffPair(float3(1.0), float3(1.0)));
    var scalarReverse = diffPair(1.0, 0.0);
    bwd_diff(scalarSine)(scalarReverse, 1.0);
    var vectorReverse = diffPair(float3(1.0), float3(0.0));
    bwd_diff(vectorSine)(vectorReverse, float3(1.0));
    var baseModuleResult : float3 = addToSelf(float3(1.0));
    outputBuffer[0] =
        float4(
            scalarResult.d + scalarReverse.d,
            vectorResult.d + vectorReverse.d + baseModuleResult);
}
