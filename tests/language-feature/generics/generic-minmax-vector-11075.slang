//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for shader-slang/slang#11075.
//
// A generic `min`/`max` constrained by `IFloat` or `IInteger` and specialized on a builtin
// vector must reach the concrete element-wise vector overload and produce the same componentwise
// result on every backend. The shared CHECK buffer across cpu/cuda/vk/mtl is the cross-target
// parity gate. `double` is not a Metal type, so double vectors are covered by
// generic-minmax-double-vector-11075.slang, which omits `-mtl`.

func genMin<T : IFloat>(a : T, b : T) -> T
{
    return min(a, b);
}
func genMax<T : IFloat>(a : T, b : T) -> T
{
    return max(a, b);
}

func genMinI<T : IInteger>(a : T, b : T) -> T
{
    return min(a, b);
}
func genMaxI<T : IInteger>(a : T, b : T) -> T
{
    return max(a, b);
}

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a2 : float2 = float2(1, 5); var b2 : float2 = float2(4, 2);
    var a3 : float3 = float3(1, 5, 3); var b3 : float3 = float3(4, 2, 6);
    var a4 : float4 = float4(8, 5, 3, 1); var b4 : float4 = float4(7, 2, 6, 4);

    var mn2 : float2 = genMin(a2, b2);
    var mx3 : float3 = genMax(a3, b3);
    var mn4 : float4 = genMin(a4, b4);
    var mx4 : float4 = genMax(a4, b4);

    var ai : int3 = int3(9, 2, 5); var bi : int3 = int3(3, 8, 5);
    var mniC : int3 = genMinI(ai, bi);
    var mxiC : int3 = genMaxI(ai, bi);

    var au : uint4 = uint4(9, 2, 5, 1); var bu : uint4 = uint4(3, 8, 5, 7);
    var mxu : uint4 = genMaxI(au, bu);

    var al : uint64_t2 = uint64_t2(9, 2); var bl : uint64_t2 = uint64_t2(3, 8);
    var mnl : uint64_t2 = genMinI(al, bl);

    var i : int = 0;
    outputBuffer[i++] = mn2.x; // CHECK: 1.0
    outputBuffer[i++] = mn2.y; // CHECK: 2.0

    outputBuffer[i++] = mx3.x; // CHECK: 4.0
    outputBuffer[i++] = mx3.y; // CHECK: 5.0
    outputBuffer[i++] = mx3.z; // CHECK: 6.0

    outputBuffer[i++] = mn4.x; // CHECK: 7.0
    outputBuffer[i++] = mn4.y; // CHECK: 2.0
    outputBuffer[i++] = mn4.z; // CHECK: 3.0
    outputBuffer[i++] = mn4.w; // CHECK: 1.0

    outputBuffer[i++] = mx4.x; // CHECK: 8.0
    outputBuffer[i++] = mx4.y; // CHECK: 5.0
    outputBuffer[i++] = mx4.z; // CHECK: 6.0
    outputBuffer[i++] = mx4.w; // CHECK: 4.0

    outputBuffer[i++] = float(mniC.x); // CHECK: 3.0
    outputBuffer[i++] = float(mniC.y); // CHECK: 2.0
    outputBuffer[i++] = float(mniC.z); // CHECK: 5.0

    outputBuffer[i++] = float(mxiC.x); // CHECK: 9.0
    outputBuffer[i++] = float(mxiC.y); // CHECK: 8.0
    outputBuffer[i++] = float(mxiC.z); // CHECK: 5.0

    outputBuffer[i++] = float(mxu.x); // CHECK: 9.0
    outputBuffer[i++] = float(mxu.y); // CHECK: 8.0
    outputBuffer[i++] = float(mxu.z); // CHECK: 5.0
    outputBuffer[i++] = float(mxu.w); // CHECK: 7.0

    outputBuffer[i++] = float(mnl.x); // CHECK: 3.0
    outputBuffer[i++] = float(mnl.y); // CHECK: 2.0
}
