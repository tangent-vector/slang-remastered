//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for issue #7748: Dictionary key collision in multi-level break processing
// This test specifically exercises the case of "continue inside a switch that is inside a for loop"
// which was identified as the root cause of the dictionary collision issue.

func testContinueInSwitchInLoop(value : int) -> int {
    var result : int = 0;

    for (var i : int = 0; i < 3; ++i) {
        switch (value) {
            case 0:
                result += 1;
                continue; // This continue should go to the for loop
            case 1:
                result += 2;
                break; // This break goes to the switch
            default:
                result += 3;
                break;
        }
        result += 10; // This should be skipped when continue is used
    }

    return result;
}

func processValues() -> int {
    var sum : int = 0;
    sum += testContinueInSwitchInLoop(0); // Should be 3 (1+1+1, no +10s due to continue)
    sum += testContinueInSwitchInLoop(1); // Should be 36 (2+10, 2+10, 2+10)
    sum += testContinueInSwitchInLoop(2); // Should be 39 (3+10, 3+10, 3+10)
    return sum;
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain() {
    var result : int = processValues();
    outputBuffer[0] = result;
    //CHECK: 78
}