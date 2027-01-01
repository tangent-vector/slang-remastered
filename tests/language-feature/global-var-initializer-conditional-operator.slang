// The initializer of a global variable is code that runs, so a `?:` with a scalar condition in
// it evaluates only the operand that the condition selects, as it does in the body of a function.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

//TEST_INPUT:ubuffer(data=[0 0 0 0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<int>;

// Each evaluated operand sets its own bit, so the mask shows exactly which operands ran.
@Strand var gEvaluated : int = 0;

func evaluate(bit : int, value : int) -> int
{
    gEvaluated |= 1 << bit;
    return value;
}

@Strand var gTrue : bool = true;
@Strand var gFalse : bool = false;

@Strand var gFirst : int = gTrue ? evaluate(0, 10) : evaluate(1, 11);
@Strand var gSecond : int = gFalse ? evaluate(2, 20) : evaluate(3, 21);

// The selected operand of the outer `?:` is itself a `?:`.
@Strand var gNested : int = gTrue ? (gFalse ? evaluate(4, 30) : evaluate(5, 31)) : evaluate(6, 32);

// A condition that calls a function is evaluated as well, and selects one operand.
@Strand var gCondition : int = evaluate(7, 1) > 0 ? evaluate(8, 40) : evaluate(9, 41);

struct Settings
{
    // A static member is a global variable as well.
    static @Strand var gMember : int = gFalse ? evaluate(10, 50) : evaluate(11, 51);
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // CHECK: 10
    outputBuffer[0] = gFirst;
    // CHECK-NEXT: 21
    outputBuffer[1] = gSecond;
    // CHECK-NEXT: 31
    outputBuffer[2] = gNested;
    // CHECK-NEXT: 40
    outputBuffer[3] = gCondition;
    // CHECK-NEXT: 51
    outputBuffer[4] = Settings.gMember;

    // Bits 0, 3, 5, 7, 8 and 11 are set: 1 + 8 + 32 + 128 + 256 + 2048.
    // CHECK-NEXT: 2473
    outputBuffer[5] = gEvaluated;
}
