// Test generic value parameters with default values.
// When no explicit value argument is provided, the default value should be used.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

struct FixedArray<let N : uint = 4>
{
    var elems : int[N];

    func sum() -> int
    {
        var result : int = 0;
        for (var i : uint = 0; i < N; i++)
            result = result + elems[i];
        return result;
    }
}

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // Default N = 4: array has 4 elements
    var arr4 : FixedArray<>;
    arr4.elems[0] = 1;
    arr4.elems[1] = 2;
    arr4.elems[2] = 3;
    arr4.elems[3] = 4;
    outputBuffer[0] = arr4.sum();
    // CHECK: 10

    // Explicit N = 2: array has 2 elements
    var arr2 : FixedArray<2>;
    arr2.elems[0] = 10;
    arr2.elems[1] = 20;
    outputBuffer[1] = arr2.sum();
    // CHECK: 30
}
