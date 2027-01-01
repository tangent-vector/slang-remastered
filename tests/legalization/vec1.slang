//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// CHECK:      23
// CHECK-NEXT: 23
// CHECK-NEXT: 23
// CHECK-NEXT: 23

// This test tests that the 1-vector legalization works correctly.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// This struct helps test that nested access through 1-vectors works
struct V
{
    // 1-vector of 1-vector
    var oo : vector<vector<float, 1>, 1>;

    // 1-vector of n-vector
    var on : vector<vector<float, 4>, 1>;

    // n-vector of 1-vector
    var no : vector<vector<float, 1>, 4>;
}

func get1Vec(x : int) -> vector<int, 1>
{
    return x;
}

func getV() -> V
{
    var v : V;

    // Test swizzle store
    v.oo.x.x = 1;

    // Test assigning into subscript
    v.on[0].wzyx = float4(4,3,2,1);

    // Test assigning from vector
    v.no.x = vector<float, 1>(1);

    // Test assigning from scalar
    v.no.y.x = 2;

    // Test assigning from vector of vector
    v.no.wz = vector<vector<float, 1>, 2>(3,4);

    return v;
}

func sumV(v : V) -> float
{
    return v.oo[0][0]
        + v.on.x.x
        + v.on.x.y
        + v.on.x.z
        + v.on.x.w
        // Test arithmetic
        + (v.no.x + v.no.y + v.no.z + v.no.w).x;
}

func splat(v : vector<float, 1>) -> float3
{
    // Test swizzle
    return v.xxx;
}

// This function helps test that this legalization happens with generic length
// vectors specialized to 1
func triangle<let N : int>() -> float
{
    var v : vector<float, N>;
    for(var i : int = 0; i < N; ++i)
        v[i] = i+1;

    var ret : float = 0;
    for(var i : int = 0; i < N; ++i)
        ret += v[i];
    return ret;
}

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    let v : V = getV();
    outputBuffer[dispatchThreadID.x]
        = sumV(v)
        + triangle<1>()
        + splat(v.oo.x).z;
}
