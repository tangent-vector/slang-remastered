//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// An `in` parameter receives a copy of its argument taken before the call, so it keeps the old
// value when the same variable is also passed to a parameter that the call writes. The struct
// cases are in `in-param-struct-copied-before-call.slang`.

[noinline]
func inThenInout(a : int, b : inout int) -> int
{
    b = 5;
    return a;
}

[noinline]
func inThenOut(a : int, b : out int) -> int
{
    b = 5;
    return a;
}

[noinline]
func inThenRef(a : int, b : ref int) -> int
{
    b = 5;
    return a;
}

//TEST_INPUT:ubuffer(data=[1 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var x : int = outputBuffer[0];
    // CHECK: 1
    outputBuffer[0] = inThenInout(x, x);
    // CHECK-NEXT: 5
    outputBuffer[1] = x;

    x = 1;
    // CHECK-NEXT: 1
    outputBuffer[2] = inThenOut(x, x);
    // CHECK-NEXT: 5
    outputBuffer[3] = x;

    x = 1;
    // CHECK-NEXT: 1
    outputBuffer[4] = inThenRef(x, x);
    // CHECK-NEXT: 5
    outputBuffer[5] = x;
}
