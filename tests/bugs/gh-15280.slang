//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -render-features half

// Regression test for shader-slang/slang#15280: the C++ target needs a unary `-` for the software
// `half` type and arithmetic, unary and comparison operators for `Vector<half, N>`.

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // With `tid.x == 0`: h == 2, a == (2, 2, 2, 2), b == (3, 3, 3, 3).
    var h : half = half(tid.x + 2);
    var a : half4 = half4(tid.x + 2);
    var b : half4 = half4(tid.x + 3);

    // CHECK: -2.0
    outputBuffer[0] = float(-h);
    // CHECK-NEXT: 5.0
    outputBuffer[1] = float((a + b * a - b).x);
    // CHECK-NEXT: -2.0
    outputBuffer[2] = float((-a).x);
    // CHECK-NEXT: 1.5
    outputBuffer[3] = float((b / a).x);
    // CHECK-NEXT: 1.0
    outputBuffer[4] = (a < b).x ? 1.0f : 0.0f;
    // CHECK-NEXT: 0.0
    outputBuffer[5] = (a == b).x ? 1.0f : 0.0f;
}
