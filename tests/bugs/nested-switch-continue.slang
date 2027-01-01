// nested-switch-continue.slang

// Disable FXC DX11 because currently FXC can't compile with
// "error X3708: 'continue' cannot be used in a switch"
//TEST:COMPARE_COMPUTE(targets=all):

func testWhile(r : int) -> int {
    var result : int = 0;
    var i : int = 0;
    while (i < 3) {
        i += 1;
        switch (r) {
        case 0:
            // continue to while loop, not increment result
            continue;
        default:
            // should only exit the switch,
            // will execute the remaining code in the while loop
            break;
        }
        result += 1;
    }
    return result;
}

//TEST_INPUT:ubuffer(data=[0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] dispatchThreadID : int3)
{
    outputBuffer[0] = testWhile(0);
    outputBuffer[1] = testWhile(1);
}
