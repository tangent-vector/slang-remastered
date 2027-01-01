//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for shader-slang/slang#11075: `double` vectors and matrices.
//
// This is the `double` counterpart of generic-minmax-vector-11075.slang, split into its own file
// because Metal has no `double` type.

func genMin<T : IFloat>(a : T, b : T) -> T
{
    return min(a, b);
}
func genMax<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var ad : double2 = double2(1.5, 9.0); var bd : double2 = double2(4.0, 2.5);
    var mnd : double2 = genMin(ad, bd);

    var ce : double3 = double3(7.5, 1.0, 4.0); var de : double3 = double3(2.0, 6.0, 4.0);
    var mxe : double3 = genMax(ce, de);

    var m1 : double2x2 = double2x2(1.5, 9.0, 4.0, 0.5); var m2 : double2x2 = double2x2(4.0, 2.5, 3.0, 8.0);
    var mnm : double2x2 = genMin(m1, m2);
    var mxm : double2x2 = genMax(m1, m2);

    var i : int = 0;
    outputBuffer[i++] = float(mnd.x); // CHECK: 1.5
    outputBuffer[i++] = float(mnd.y); // CHECK: 2.5

    outputBuffer[i++] = float(mxe.x); // CHECK: 7.5
    outputBuffer[i++] = float(mxe.y); // CHECK: 6.0
    outputBuffer[i++] = float(mxe.z); // CHECK: 4.0

    outputBuffer[i++] = float(mnm[0][0]); // CHECK: 1.5
    outputBuffer[i++] = float(mnm[0][1]); // CHECK: 2.5
    outputBuffer[i++] = float(mnm[1][0]); // CHECK: 3.0
    outputBuffer[i++] = float(mnm[1][1]); // CHECK: 0.5
    outputBuffer[i++] = float(mxm[0][0]); // CHECK: 4.0
    outputBuffer[i++] = float(mxm[0][1]); // CHECK: 9.0
    outputBuffer[i++] = float(mxm[1][0]); // CHECK: 4.0
    outputBuffer[i++] = float(mxm[1][1]); // CHECK: 8.0
}
