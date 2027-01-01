// array-out-of-bounds-2.slang

// Test the specific scenario from the issue (array of size 3, accessing index 3)

//TEST:SIMPLE(diag=CHECK): -target spirv -entry computeMain -stage compute

struct SH3_t
{
    var coeffs : float[4];
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    var a : SH3_t[3];
    var b : SH3_t;

    for (var i : int = 0; i < 3; ++i)
    {
        // The index is in bounds, but `a` is never initialized, so reading it
        // is a use of an uninitialized variable.
        outputBuffer[i] = a[i].coeffs[0];
//CHECK:                ^ use of uninitialized variable
//CHECK:                ^ use of uninitialized variable 'a'
    }

    // This reproduces the issue - accessing index 3 in array of size 3
    // Note: This error comes from IR passes so has no source location
//CHECK: array index out of bounds
//CHECK: array index '3' is out of bounds for array of size '3'.
    outputBuffer[3] = a[3].coeffs[0];
//CHECK:            ^ use of uninitialized variable
//CHECK:            ^ use of uninitialized variable 'a'
}
