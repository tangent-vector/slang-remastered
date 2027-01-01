//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -experimental-feature

// Regression test for shader-slang/slang#11075: with `slang.numerics.differentiable` imported, a
// generic that names `IDifferentiableRealOrderingFunctions` next to `IComparable` or `IFloat` must
// resolve `min`/`max` without ambiguity. The numerics overload (rank -10) outranks the core
// `IFloat` (-11) and `IComparable` (-13) overloads.

import slang.numerics.differentiable;

func maxComparableOrdering<T : IComparable & IDifferentiableRealOrderingFunctions>(a : T, b : T) -> T
{
    return max(a, b);
}
func minFloatOrdering<T : IFloat & IDifferentiableRealOrderingFunctions>(a : T, b : T) -> T
{
    return min(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : float3 = float3(1, 5, 3); var b : float3 = float3(4, 2, 6);
    var mx : float3 = maxComparableOrdering(a, b);
    var mn : float3 = minFloatOrdering(a, b);

    var i : int = 0;
    outputBuffer[i++] = mx.x; // CHECK: 4.0
    outputBuffer[i++] = mx.y; // CHECK-NEXT: 5.0
    outputBuffer[i++] = mx.z; // CHECK-NEXT: 6.0
    outputBuffer[i++] = mn.x; // CHECK-NEXT: 1.0
    outputBuffer[i++] = mn.y; // CHECK-NEXT: 2.0
    outputBuffer[i++] = mn.z; // CHECK-NEXT: 3.0
}
