// With debug information, a force-inlined helper given a uniform argument in a struct
// `static const` initializer compiles for C++ and Metal, and the initializers evaluate to 3, 5
// and 9 on CPU and CUDA. The SIMPLE lanes check only that the compile completes. The helper is
// inlined outside any function, where its debug instructions are not cloned. `GenericHolder`
// uses `[__unsafeForceInlineEarly]` because that inlines before specialization, while the
// initializer is still in the body of the generic.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF): -output-using-type -Xslang -g

//TEST_INPUT: set divisor = 4
param divisor : int;

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[__readNone]
[ForceInline]
func ceilDiv(a : int, b : int) -> int
{
    return (a + b - 1) / b;
}

[__readNone]
[ForceInline]
func addOne(a : int) -> int
{
    return a + 1;
}

[__readNone]
[__unsafeForceInlineEarly]
func addTwo(a : int) -> int
{
    return a + 2;
}

struct Holder
{
    static @Compile let kQuotient : int = ceilDiv(10, divisor);
    static @Compile let kSum : int = addOne(divisor);
}

struct GenericHolder<let N : int>
{
    static @Compile let kSum : int = addTwo(divisor + N);
}

// CPP: void _computeMain(
// METAL: void computeMain(

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = Holder.kQuotient;
    outputBuffer[tid.x + 1] = Holder.kSum;
    outputBuffer[tid.x + 2] = GenericHolder<3>.kSum;
    // BUF: type: int32_t
    // BUF-NEXT: 3
    // BUF-NEXT: 5
    // BUF-NEXT: 9
}
