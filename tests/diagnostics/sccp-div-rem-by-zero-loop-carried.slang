//TEST:SIMPLE(diag=CHECK):-target spirv -entry computeMain -stage compute

// IR SCCP reports a division or remainder by zero (E30002) only when it has proven the divisor to
// be the constant 0. Until the propagation converges, the lattice value of a loop-carried
// variable is a guess based on the loop edges visited so far, so SCCP does not report a divisor
// of 0 that comes from such a guess (#14893). Whether a division may run with a divisor of 0 at
// run time depends on every value that the divisor can take, which constant propagation does not
// track; `tests/diagnostics/sccp-target-defined-loop-carried.slang` covers the same policy for
// target-defined values.
//
// In the `skippedFirstIteration` functions, the division never runs with a divisor of 0: the
// divisor is 0 only on the first iteration, which skips the division. SCCP cannot decide the
// guard, and it evaluates the division with the guess `divisor == 0` before it visits the back
// edge, so reporting that guess would be a false error.
//
// In the `zeroFirstIteration` and `zeroLaterIterations` functions, the division does run with a
// divisor of 0, but the divisor is not a constant, so E30002 does not apply. SCCP sees 0 first in
// the former and 1 first in the latter, so reporting its guesses would flag only one of them.
//
// In the `zeroEveryIteration` functions, the divisor is 0 on every iteration, so SCCP proves it
// constant and reports the division.

param outputBuffer : RWStructuredBuffer<int>;

// Each loop is in its own function, because the order in which SCCP visits edges depends on the
// surrounding code.

func divSkippedFirstIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = tid.x; i < tid.y; i++)
    {
        if (i != tid.x)
            outputBuffer[i] = 1 / divisor;
        divisor = 1;
    }
}

func remSkippedFirstIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = tid.x; i < tid.y; i++)
    {
        if (i != tid.x)
            outputBuffer[i] = 1 % divisor;
        divisor = 1;
    }
}

func divZeroFirstIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 / divisor;
        divisor = 1;
    }
}

func remZeroFirstIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 % divisor;
        divisor = 1;
    }
}

func divZeroLaterIterations(tid : uint3)
{
    var divisor : int = 1;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 / divisor;
        divisor = 0;
    }
}

func remZeroLaterIterations(tid : uint3)
{
    var divisor : int = 1;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 % divisor;
        divisor = 0;
    }
}

func divZeroEveryIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 / divisor;
//CHECK:                    ^ divide by zero
        divisor = 0;
    }
}

func remZeroEveryIteration(tid : uint3)
{
    var divisor : int = 0;
    for (var i : uint = 0; i < tid.x; i++)
    {
        outputBuffer[i] = 1 % divisor;
//CHECK:                    ^ divide by zero
        divisor = 0;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    divSkippedFirstIteration(tid);
    remSkippedFirstIteration(tid);
    divZeroFirstIteration(tid);
    remZeroFirstIteration(tid);
    divZeroLaterIterations(tid);
    remZeroLaterIterations(tid);
    divZeroEveryIteration(tid);
    remZeroEveryIteration(tid);
}
