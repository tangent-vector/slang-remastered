// Regression test for issue #9526:
// Compiler crash during specialization when passing `none` to `Optional<DifferentialPair<T>>`.
//
// The intent here is compilation-only: the shader is trivial and just ensures the frontend +
// specialization pipeline can handle passing `none` without materializing/specializing a dummy `T`.
//
// Compilation-only regression test: should not crash during specialization.
// Note: specify `-o` so slang-test doesn't treat SPIR-V text on stdout as a failure.
//TEST:SIMPLE: -target spirv -o gh-9526.spv

struct MyStruct : IDifferentiable
{
    var a : int;
    var b : int;
}

func processOptionalDiffPair(s : Optional<DifferentialPair<MyStruct>>) -> int
{
    if (s.hasValue)
    {
        var x : int = s.value.p.a + s.value.p.b;
        return x;
    }
    return 0;
}

param outBuffer : RWStructuredBuffer<int>;

[shader("compute")]
entry_point computeMain()
{
    // "Has value" case (idiomatic): assign a `T` into `Optional<T>` to construct an optional-with-value.
    // Here `T` is `DifferentialPair<MyStruct>`.
    var dp : DifferentialPair<MyStruct> = diffPair(MyStruct(1, 2));
    var optWithValue : Optional<DifferentialPair<MyStruct>> = dp;
    outBuffer[0] = processOptionalDiffPair(optWithValue);

    // This used to crash during specialization.
    outBuffer[1] = processOptionalDiffPair(none);
}

