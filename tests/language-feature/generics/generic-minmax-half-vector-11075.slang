//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type -render-features half

// Regression test for shader-slang/slang#11075: `half` scalars, vectors and matrices, which need
// the `half` render feature on cuda/vk.

func genMin<T : IFloat>(a : T, b : T) -> T
{
    return min(a, b);
}
func genMax<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var mn : half2 = genMin(half2(1.5h, 9.0h), half2(4.0h, 2.5h));
    var mx : half3 = genMax(half3(7.5h, 1.0h, 4.0h), half3(2.0h, 6.0h, 4.0h));
    var smn : half = genMin(half(3.5h), half(0.5h));
    var smx : half = genMax(half(3.5h), half(0.5h));
    var m1 : half2x2 = half2x2(1.5h, 9.0h, 4.0h, 0.5h); var m2 : half2x2 = half2x2(4.0h, 2.5h, 3.0h, 8.0h);
    var mnm : half2x2 = genMin(m1, m2);
    var mxm : half2x2 = genMax(m1, m2);

    var i : int = 0;
    outputBuffer[i++] = float(mn.x); // CHECK: 1.5
    outputBuffer[i++] = float(mn.y); // CHECK: 2.5
    outputBuffer[i++] = float(mx.x); // CHECK: 7.5
    outputBuffer[i++] = float(mx.y); // CHECK: 6.0
    outputBuffer[i++] = float(mx.z); // CHECK: 4.0
    outputBuffer[i++] = float(smn);  // CHECK: 0.5
    outputBuffer[i++] = float(smx);  // CHECK: 3.5
    outputBuffer[i++] = float(mnm[0][0]); // CHECK: 1.5
    outputBuffer[i++] = float(mnm[0][1]); // CHECK: 2.5
    outputBuffer[i++] = float(mnm[1][0]); // CHECK: 3.0
    outputBuffer[i++] = float(mnm[1][1]); // CHECK: 0.5
    outputBuffer[i++] = float(mxm[0][0]); // CHECK: 4.0
    outputBuffer[i++] = float(mxm[0][1]); // CHECK: 9.0
    outputBuffer[i++] = float(mxm[1][0]); // CHECK: 4.0
    outputBuffer[i++] = float(mxm[1][1]); // CHECK: 8.0
}
