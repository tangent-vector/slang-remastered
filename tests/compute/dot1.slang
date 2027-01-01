//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Test for dot product with 1-element vectors (float and int)

// CHECK: 8

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Float dot product with 1-element vectors
    var floatVec1 : vector<float, 1> = vector<float, 1>(2.0);
    var floatVec2 : vector<float, 1> = vector<float, 1>(2.0);
    var floatDot : float = dot(floatVec1, floatVec2); // 2.0 * 2.0 = 4.0

    // Int dot product with 1-element vectors
    var intVec1 : vector<int, 1> = vector<int, 1>(2);
    var intVec2 : vector<int, 1> = vector<int, 1>(2);
    var intDot : int = dot(intVec1, intVec2); // 2 * 2 = 4

    // Add them together and convert to int
    var result : int = int(floatDot) + intDot; // 4 + 4 = 8

    outputBuffer[0] = result;
}
