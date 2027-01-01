// A module with no autodiff constructs must still compile and produce correct
// results when the autodiff finalization passes (finalizeAutoDiffPass /
// lowerDiffTypeInfoInsts) are skipped for derivative-free modules.
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// A derivative-free module takes the skip path in linkAndOptimizeIR: the cheap
// stripAutoDiffDecorations runs (so eliminateDeadCode can drop the core-module
// autodiff builtins), but the whole-module finalizeAutoDiffPass is skipped.
// PASS-NOT: ### AFTER finalizeAutoDiffPass:
// PASS: ### AFTER stripAutoDiffDecorations:
// PASS-NOT: ### AFTER finalizeAutoDiffPass:

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

struct Accumulator
{
    var value : float;
    [mutating]
    func add(x : float) { value += x; }
}

func scaledSum(x : float) -> float
{
    var acc : Accumulator = Accumulator(0.0);
    for (var i : int = 1; i <= 3; ++i)
        acc.add(x * float(i));
    return acc.value; // x * (1 + 2 + 3) = 6x
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] = scaledSum(2.0f);
    outputBuffer[1] = scaledSum(0.5f);
    // CHECK: 12.0
    // CHECK: 3.0
}
