//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for shader-slang/slang#11075: generic code that names `IComparable` or
// `IArithmetic` next to `IFloat` or `IInteger` also reaches the concrete vector overloads. Overload
// resolution compares conversion cost before rank. A directly named `IComparable` costs nothing,
// and `IArithmetic` reaches the `IComparable` overload through one refinement, as `IFloat` reaches
// `__IMinMax`, so these spellings rely on `min`/`max` overloads constrained by `IFloat` and
// `IInteger` themselves, ranked above the `IComparable` ones.

func minFloatComparable<T : IFloat & IComparable>(a : T, b : T) -> T
{
    return min(a, b);
}
func maxFloatComparableWhere<T>(a : T, b : T) -> T
    where T : IFloat
    where T : IComparable
{
    return max(a, b);
}
func minFloatArithmetic<T : IFloat & IArithmetic>(a : T, b : T) -> T
{
    return min(a, b);
}
func maxIntegerComparable<T : IInteger & IComparable>(a : T, b : T) -> T
{
    return max(a, b);
}
func minIntegerArithmetic<T : IInteger & IArithmetic>(a : T, b : T) -> T
{
    return min(a, b);
}

// This file only compiles if `min` on a type that is both `IFloat` and `IInteger` is unambiguous.
// Both candidate overloads dispatch to the same `__IMinMax` witness, so either choice is correct.
func minFloatAndInteger<T : IFloat & IInteger>(a : T, b : T) -> T
{
    return min(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : float3 = float3(1, 5, 3); var b : float3 = float3(4, 2, 6);
    var c : int3 = int3(9, 2, 5); var d : int3 = int3(3, 8, 5);

    var r0 : float3 = minFloatComparable(a, b);
    var r1 : float3 = maxFloatComparableWhere(a, b);
    var r2 : float3 = minFloatArithmetic(a, b);
    var r3 : int3 = maxIntegerComparable(c, d);
    var r4 : int3 = minIntegerArithmetic(c, d);

    var i : int = 0;
    outputBuffer[i++] = r0.x; // CHECK: 1.0
    outputBuffer[i++] = r0.y; // CHECK-NEXT: 2.0
    outputBuffer[i++] = r0.z; // CHECK-NEXT: 3.0
    outputBuffer[i++] = r1.x; // CHECK-NEXT: 4.0
    outputBuffer[i++] = r1.y; // CHECK-NEXT: 5.0
    outputBuffer[i++] = r1.z; // CHECK-NEXT: 6.0
    outputBuffer[i++] = r2.x; // CHECK-NEXT: 1.0
    outputBuffer[i++] = r2.y; // CHECK-NEXT: 2.0
    outputBuffer[i++] = r2.z; // CHECK-NEXT: 3.0
    outputBuffer[i++] = float(r3.x); // CHECK-NEXT: 9.0
    outputBuffer[i++] = float(r3.y); // CHECK-NEXT: 8.0
    outputBuffer[i++] = float(r3.z); // CHECK-NEXT: 5.0
    outputBuffer[i++] = float(r4.x); // CHECK-NEXT: 3.0
    outputBuffer[i++] = float(r4.y); // CHECK-NEXT: 2.0
    outputBuffer[i++] = float(r4.z); // CHECK-NEXT: 5.0
}
