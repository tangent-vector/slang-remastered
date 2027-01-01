// Companion to `gh-12458-generic-builtin-operator-fast-path.slang`: `vector<T,N> == vector<T,N>`
// for a generic `T : __BuiltinFloatingPointType` (or `__BuiltinIntegerType`/`__BuiltinLogicalType`)
// must decline the builtin-operator fast path and fall through to `glsl.meta.slang`'s
// `bool operator==<T:__BuiltinArithmeticType,N>(vector<T,N>, vector<T,N>)` (`[OverloadRank(15)]`,
// visible on every target regardless of GLSL scope), which reduces the comparison to a single
// `bool` via `all(equal(...))`. Real code (`tests/metal/math-vector.slang`'s generic
// `Test_Vector<T:__BuiltinFloatingPointType,N>`) relies on `vec == vec` type-checking as `bool`
// directly in a boolean context (e.g. `voidResult && zero == outFloat1`); widening the fast path
// to recognize generic element types without this decline made it fire here too, producing the
// raw per-component `vector<bool,N>` instead, which fails to coerce to `bool` and broke that test.
//
// This is a separate file from the main fast-path test, not an addition to it, because it uses
// `COMPARE_COMPUTE` rather than `INTERPRET`.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type

func eqVecT<T : __BuiltinFloatingPointType>(a : vector<T, 3>, b : vector<T, 3>) -> bool
{
    return a == b;
}

//TEST_INPUT: set outputBuffer = out ubuffer(data=[0 0], stride=4)
param outputBuffer : RWStructuredBuffer<int>;

[numthreads(1, 1, 1)]
[shader("compute")]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    outputBuffer[0] =
        eqVecT<float>(vector<float, 3>(1.0, 2.0, 3.0), vector<float, 3>(1.0, 2.0, 3.0)) ? 1 : 0;
    outputBuffer[1] =
        eqVecT<float>(vector<float, 3>(1.0, 2.0, 3.0), vector<float, 3>(1.0, 2.0, 9.0)) ? 1 : 0;
    // CHECK: 1
    // CHECK-NEXT: 0
}
