// Language feature test: void-cast to prevent a `[NoDiscard]` error
//
// A `(void)` cast is the idiomatic way to silence the `[NoDiscard]`
// discarded-result error: casting the result to `void` counts as *using*
// it, so `(void)incrementValue(...)` type-checks without the error.
//
// This test verifies the following:
// - a `(void)` cast compiles (which was not the case before GitHub issue 11315 was fixed)
// - `void`-casting the return value of a `[NoDiscard]` function silences the related error (E30059)
// - a `(void)` cast does not remove the side effects of the expression cast to void
//
// See also https://github.com/shader-slang/slang/issues/11315

//TEST:SIMPLE(filecheck=CHECK_SPIRV):-target spirv-asm -entry computeMain -stage compute -warnings-as-errors all
//TEST:COMPARE_COMPUTE(targets=vk, filecheck-buffer=CHECK_BUF):-output-using-type -xslang -warnings-as-errors -xslang all

//TEST_INPUT:ubuffer(data=[12345678], count=1, stride=4):out,name=output
param output : RWStructuredBuffer<uint>;

enum StatusCode
{
    Success = 0,
    Overflow = 1
}

[NoDiscard] func incrementValue(val : inout uint) -> StatusCode
{
    var prevVal : uint = val;

    ++val;

    // overflow detection
    return prevVal < val ? StatusCode.Success : StatusCode.Overflow;
}

// Compilation success checks:
// CHECK_SPIRV: OpEntryPoint
// CHECK_HLSL: void computeMain

// Side effect check
// CHECK_BUF: 12345679

[shader("compute")]
[numthreads(1,1,1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // ignore overflow status code
    void(incrementValue(output[0]));
}
