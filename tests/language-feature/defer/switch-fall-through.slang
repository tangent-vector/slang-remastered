//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK):-output-using-type

// A `defer` in a case of a `switch` runs when control leaves the case, which includes falling
// through into the next case.
//
// With branch coverage, the `switch` goes to a block per case that counts the case and then
// branches to the code of the case. Only branches lead to the first block of that code then:
// the one from the counting block, and the one from the case that falls through, which has a
// pending `defer`. The second test compiles the function in that form.

//TEST_INPUT:ubuffer(data=[0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Returns the digits of the statements that ran, in the order in which they ran.
func fallThrough(which : int) -> int
{
    var trace : int = 0;
    switch (which)
    {
    case 0:
        defer trace = trace * 10 + 1;
        trace = trace * 10 + 2;
    default:
        defer trace = trace * 10 + 3;
        trace = trace * 10 + 4;
    case 1:
        trace = trace * 10 + 5;
        break;
    case 2:
        trace = trace * 10 + 6;
        break;
    }
    return trace;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : uint3)
{
    // CHECK: 21435
    outputBuffer[0] = fallThrough(0);
    // CHECK-NEXT: 5
    outputBuffer[1] = fallThrough(1);
    // CHECK-NEXT: 6
    outputBuffer[2] = fallThrough(2);
    // CHECK-NEXT: 435
    outputBuffer[3] = fallThrough(3);
}

// COVERAGE: _computeMain(
