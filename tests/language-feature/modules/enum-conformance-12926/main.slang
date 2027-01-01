// Regression for https://github.com/shader-slang/slang/issues/12926.
//
// The declarations are split across `__include` fragments to mirror #12926's cross-fragment
// module; the trigger is checkModule's extension-first pass, which is independent of `__include`
// order. That pass evaluates `Hints : __EnumType` (via the extension in ext.slang) before
// `Hints`'s own declaration is traversed; the enum's synthesized `__EnumType` conformance must
// still be found by the later `is_set<T : __EnumType>` call.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

module test_enum_conformance_12926;

include enums;
include ext;

public func is_set<T : __EnumType>(value : T, flag : T) -> bool
{
    return (__slang_noop_cast<T.__Tag>(value) & __slang_noop_cast<T.__Tag>(flag)) ==
           __slang_noop_cast<T.__Tag>(flag);
}

//TEST_INPUT:ubuffer(data=[0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<uint>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var hints : Hints = Hints.b;
    outputBuffer[0] = is_set(hints, Hints.b) ? 1u : 0u;
    // CHECK: 1
}
