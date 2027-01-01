//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK): -output-using-type

// Verify that generic constructor type parameters are inferred
// from the argument types at the call site without explicit specialization.

struct Accumulator
{
    var result : int;

    init<T : IInteger>(a : T, b : T)
    {
        result = a.toInt() * b.toInt();
    }
}

struct Pair
{
    var sum : int;

    init<T : IInteger, U : IInteger>(first : T, second : U)
    {
        sum = first.toInt() + second.toInt();
    }
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // T inferred as int8_t from both arguments
    var acc : Accumulator = Accumulator(int8_t(3), int8_t(5));
    // CHECK: 15
    outputBuffer[0] = acc.result;

    // T inferred as int16_t
    var acc2 : Accumulator = Accumulator(int16_t(4), int16_t(6));
    // CHECK: 24
    outputBuffer[1] = acc2.result;

    // T inferred as int8_t, U inferred as int16_t (multi-parameter inference)
    var p : Pair = Pair(int8_t(10), int16_t(20));
    // CHECK: 30
    outputBuffer[2] = p.sum;

    // T inferred as int64_t, U inferred as int16_t (wide integer inference)
    var p2 : Pair = Pair(int64_t(100), int16_t(7));
    // CHECK: 107
    outputBuffer[3] = p2.sum;
}
