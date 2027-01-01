//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test for dot product with 1-element vectors called from a generic function

// CHECK: 20

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Generic function that computes dot product for N-sized float vectors
func genericDotFloat<let N : int>(a : vector<float, N>, b : vector<float, N>) -> float
{
    return dot(a, b);
}

// Generic function that computes dot product for N-sized int vectors
func genericDotInt<let N : int>(a : vector<int, N>, b : vector<int, N>) -> int
{
    return dot(a, b);
}

// Generic function for testing with different N values
func testFloatDot<let N : int>(value : float) -> float
{
    var vec1 : vector<float, N>;
    var vec2 : vector<float, N>;

    // Initialize all components to the same value
    for (var i : int = 0; i < N; i++)
    {
        vec1[i] = value;
        vec2[i] = value;
    }

    return genericDotFloat(vec1, vec2);
}

// Generic function for testing integer dot products
func testIntDot<let N : int>(value : int) -> int
{
    var vec1 : vector<int, N>;
    var vec2 : vector<int, N>;

    // Initialize all components to the same value
    for (var i : int = 0; i < N; i++)
    {
        vec1[i] = value;
        vec2[i] = value;
    }

    return genericDotInt(vec1, vec2);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Test with N=1 (single element vectors) - this is the main test case
    var floatResult1 : float = testFloatDot<1>(3.0);  // 3.0 * 3.0 = 9.0
    var intResult1 : int = testIntDot<1>(3);          // 3 * 3 = 9

    // Test with N=2 to ensure generic function works for other sizes
    var floatResult2 : float = testFloatDot<2>(1.0);  // (1.0*1.0 + 1.0*1.0) = 2.0

    // Sum all results: 9 + 9 + 2 = 20
    var result : int = int(floatResult1) + intResult1 + int(floatResult2);

    outputBuffer[0] = result;
}
