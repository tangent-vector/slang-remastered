// Regression coverage for primitive-typed `legalizeDefUse` hoists.
//
// This test drives the non-`IRVar` path in `legalizeDefUse` with a primitive
// `float` value produced inside loop control flow that gets rewritten by
// `eliminateMultiLevelBreak`. The path must create the temp var without a
// dead default-init store.

//TEST:SIMPLE(filecheck=IR): -target spirv-asm -entry computeMain -stage compute -dump-ir-after eliminateMultiLevelBreak
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-entry computeMain -output-using-type

param outBuf : RWStructuredBuffer<float>;
//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outBuf

[ForceInline]
func chooseScalarNonVar(seed : int) -> float
{
    for (var i : int = 0; i < 2; ++i)
    {
        if (i == 0)
            continue;

        // Return expression (not local var) to exercise non-`IRVar` legalization.
        return float(seed + i);
    }

    return float(seed);
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint)
{
    if (tid != 0)
        return;

    let result = chooseScalarNonVar(4);
    outBuf[0] = result;

    // BUF: 5.0
}

// IR: ### AFTER eliminateMultiLevelBreak:
// IR-NOT: defaultConstruct
