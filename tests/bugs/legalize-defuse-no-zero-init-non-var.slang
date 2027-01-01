// Regression coverage for the non-`IRVar` `legalizeDefUse` path.
//
// This test returns a struct-typed expression directly from inside loop
// control flow, so legalization needs to handle a non-`IRVar` value that
// crosses multi-level break/continue rewrites.

//TEST:SIMPLE(filecheck=SPV):  -target spirv-asm -entry computeMain -stage compute
//TEST:SIMPLE(filecheck=IR):   -target spirv-asm -entry computeMain -stage compute -dump-ir-after eliminateMultiLevelBreak
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=BUF):-entry computeMain -output-using-type

@Compile let N : int = 8;

struct OutVec
{
    var data : float[N];
}

param outBuf : RWStructuredBuffer<float>;
//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0 0 0], stride=4):out,name=outBuf

[ForceInline]
func makeBagForSeed(seed : int) -> OutVec
{
    var output : OutVec;

    [ForceUnroll]
    for (var i : int = 0; i < N; i++)
        output.data[i] = float(seed + i);

    return output;
}

[ForceInline]
func chooseBagNonVar(seed : int) -> OutVec
{
    for (var i : int = 0; i < 2; i++)
    {
        if (i == 0)
            continue;

        // Return an expression directly so legalization handles the non-var
        // value across transformed control flow.
        return makeBagForSeed(seed + i);
    }

    return makeBagForSeed(seed);
}

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint)
{
    if (tid != 0)
        return;

    let result = chooseBagNonVar(0);
    for (var i : int = 0; i < N; i++)
        outBuf[i] = result.data[i];

    // BUF: 1.0
    // BUF-NEXT: 2.0
    // BUF-NEXT: 3.0
    // BUF-NEXT: 4.0
    // BUF-NEXT: 5.0
    // BUF-NEXT: 6.0
    // BUF-NEXT: 7.0
    // BUF-NEXT: 8.0
}

// HLSL:     void computeMain
// HLSL-NOT: {{0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?,[[:space:]]*0(\.0)?f?}}

// SPV:     OpEntryPoint
// SPV-NOT: OpConstantComposite {{.*}} %float_0 %float_0 %float_0 %float_0 %float_0 %float_0 %float_0 %float_0

// IR: ### AFTER eliminateMultiLevelBreak:
// IR-NOT: defaultConstruct
