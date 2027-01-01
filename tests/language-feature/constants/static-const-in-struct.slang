// static-const-in-struct.slang

//TEST:COMPARE_COMPUTE(targets=all):

// Test that `static const` variable declarations inside of
// a `struct` type correctly translate to constants in
// the output.

struct Test
{
    static @Compile let kArraySize : int = 4;

    // First case: test that a `static const` can
    // be used as a constant inside the scope of
    // methods on the type.
    //
    func method(val : int) -> int
    {
        var a : int[kArraySize] = int[kArraySize]();

        for(var i : int = 0; i < kArraySize; ++i)
            a[i] = i;

        return val * 16 + a[val];
    }
}

// Second case: test that a global function can
// reference and use a constant scoped within
// a structure type.
//
func globalFunc(val : int) -> int
{
    var a : int[Test.kArraySize] = int[Test.kArraySize]();

    for(var i : int = 0; i < Test.kArraySize; ++i)
        a[i] = i;

    return val * 16 + a[val];
}

func test(val : int) -> int
{
    var t : Test;
    return t.method(val) * 256 + globalFunc(val);
}


//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(4, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    var tid : int = dispatchThreadID.x;
    var inVal : int = tid;
    var outVal : int = test(inVal);
    outputBuffer[tid] = outVal;
}
