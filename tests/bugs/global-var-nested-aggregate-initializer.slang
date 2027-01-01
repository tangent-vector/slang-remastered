// A `static` variable whose initializer holds one constant aggregate inside another compiles
// for HLSL and C++. Those back ends emit a constant initializer as one expression, in which
// the inner aggregate has no declaration of its own, so it is folded into the aggregate that
// holds it.
//
// The initializer of `lastInner` has that shape: an `Optional<Inner>` is a struct of an
// `Inner` and a flag, and `none` fills the `Inner` with a placeholder value.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

struct Inner
{
    var a : int;
    var b : int;
}

@Strand var lastInner : Optional<Inner> = none;

// HLSL: lastInner_0 = { { int(0), int(0) }, false };
// CPP: lastInner_0 = { { int(0), int(0) }, false };

func exchange(inner : Inner) -> int
{
    var result : int = -1;
    if (let previous = lastInner)
        result = previous.a + previous.b;
    lastInner = inner;
    return result;
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var inner : Inner = Inner(int(tid.x) + 3, 4);
    outputBuffer[0] = exchange(inner);
    outputBuffer[1] = exchange(inner);
    // BUF: -1
    // BUF-NEXT: 7
}
