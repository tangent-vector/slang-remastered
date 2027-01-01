//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

// A general test for differentiable, force-inlined functions.
//
// This test was added to expose a bug in legalizeDefUse() where an IRVar can be be hoisted to
// after its uses (when it is already in the same block, but gets reinserted), and cause
// a validation bug.
//

[ForceInline] [PreferRecompute] [Differentiable]
func column<T : __BuiltinFloatingPointType, let R : int, let C : int>(m : matrix<T, R, C>, i : int) -> vector<T, R> {
    var result : vector<T, R>;
    [ForceUnroll]
    for (var j : int = 0; j < R; j++) {
        result[j] = m[j][i];
    }
    return result;
}

struct Data {
    var m : float4x4;
    func foo() -> float {
        return length(column(m, 0).xyz);
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] id : uint3)
{
    var data : Data;
    // Initialize matrix with some values
    data.m = float4x4(
        3.0, 0.0, 0.0, 0.0,
        0.0, 5.0, 0.0, 0.0,
        0.0, 0.0, 7.0, 0.0,
        0.0, 0.0, 0.0, 11.0);

    // Calculate and store result
    outputBuffer[0] = data.foo();

    // CHECK: type: float
    // CHECK: 3.0
}
