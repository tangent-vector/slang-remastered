// Regression test for a use-after-free during LLVMBuilder teardown of a JIT'd
// module. With debug info enabled the DIBuilder/IRBuilders hold tracking
// metadata against the LLVMContext; generateJITLibrary moves the module and
// context into ORC, so those borrowers must be released before the move.
// A module-scope global with an initializer forces an llvm.global_ctors entry,
// which makes ORC materialize (and potentially drop) the module during
// jit->initialize(), exercising the teardown ordering. This test just needs to
// run without crashing (meaningful under an ASan CI lane).
//
// Follow-up from #11951.
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type -Xslang -O0 -Xslang -g3
//TEST_INPUT:set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

@Strand var gCounter : int = computeInitialValue();

func computeInitialValue() -> int
{
    var sum : int = 0;
    for (var i : int = 0; i < 7; ++i)
        sum += i;
    return sum;
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // CHECK: 21
    outputBuffer[0] = gCounter;
}
