// A module-scope `static const` built by a `[ForceInline]` helper that divides the result of a
// call that is not inlined is evaluated where the constant is used, with or without debug
// information. The execution lanes run with debug information, which render-test enables by
// default.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=BUF):-output-using-type

[noinline]
func triple(x : int) -> int
{
    return x * 3;
}

[ForceInline]
func tripleThenDiv(a : int, b : int) -> int
{
    return triple(a) / b;
}

struct Holder
{
    static @Compile let value : int = tripleThenDiv(4, 2);
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

// CUDA-NOT: tripleThenDiv
// CUDA: void computeMain(
// CUDA: triple_0(int(4)) / int(2)
// CPP-NOT: tripleThenDiv
// CPP: void _computeMain(
// CPP: triple_0(int(4)) / int(2)
// GLSL-NOT: tripleThenDiv
// GLSL: void main(
// GLSL: triple_0(4) / 2

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[tid.x] = Holder.value;
    // BUF: 6
}
