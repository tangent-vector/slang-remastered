// A module that uses DifferentialPair directly but never calls fwd_diff/bwd_diff still
// contains DifferentialPair IR, so the autodiff finalization passes must run to lower it.
// Guards that calcRequiredLoweringPassSet marks such modules as needing autodiff lowering
// (otherwise the pair type would survive un-lowered into emission).
//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Direct DifferentialPair use marks the module as needing autodiff lowering, so it
// takes the finalize path: finalizeAutoDiffPass runs to lower the pair type.
// PASS: ### AFTER finalizeAutoDiffPass:

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var dp : DifferentialPair<float> = diffPair(3.0f, 1.0f);
    outputBuffer[0] = dp.p;
    outputBuffer[1] = dp.d;
    // CHECK: 3.0
    // CHECK: 1.0
}
