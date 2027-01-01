//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

// Regression test for https://github.com/shader-slang/slang/issues/10081
// When a [Differentiable] function takes an inout struct and reads one field
// to write to another (s.a = s.b), the backward pass must propagate the
// gradient from s.a back to s.b.

struct S : IDifferentiable
{
    var a : float;
    var b : float;
}

[Differentiable]
func just_copy_field(s : inout S)
{
    s.a = s.b;
}

[Differentiable]
func test(a : float, b : float) -> float
{
    var s : S = S(a, b);
    just_copy_field(s);
    return s.a;
}

//TEST_INPUT:ubuffer(data=[0 0 0], stride=4):out,name=outputBuffer
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // d(test)/d(b) should be 1.0 since test returns s.a which equals s.b
    var dpA : DifferentialPair<float> = diffPair(1.0, 0.0);
    var dpB : DifferentialPair<float> = diffPair(3.0, 0.0);
    bwd_diff(test)(dpA, dpB, 1.0);
    outputBuffer[0] = dpB.d;
    // CHECK: 1.0

    // d(test)/d(a) should be 0.0 since a is overwritten
    var dpA2 : DifferentialPair<float> = diffPair(1.0, 0.0);
    var dpB2 : DifferentialPair<float> = diffPair(3.0, 0.0);
    bwd_diff(test)(dpA2, dpB2, 1.0);
    outputBuffer[1] = dpA2.d;
    // CHECK: 0.0

    // Forward pass: test(1,3) = 3 since s.a = s.b = 3
    outputBuffer[2] = test(1.0, 3.0);
    // CHECK: 3.0
}
