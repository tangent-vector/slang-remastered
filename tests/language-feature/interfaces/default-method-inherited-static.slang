// Regression test for shader-slang/slang#12814.
//
// A statically specialized generic calls a *default* method declared on a *base*
// interface (`IBase.combineInPlace`), where the concrete type conforms through a
// *derived* interface (`Value : IDerived : IBase`). The default-impl witness entry
// on the nested `Value : IBase` table must be synthesized against that base table,
// not the outer `Value : IDerived` table, otherwise the inner `IBase.combine`
// lookup resolves to null and IR generation asserts.
//
// The bug is a front-end / IR-generation defect and is target-independent: the
// SPIR-V and HLSL compile-only runs below reproduce the crash without a GPU (they
// only assert that codegen succeeds), while the `-cpu` compute run additionally
// validates the computed value, guarding against silent mis-resolution.

//TEST:COMPARE_COMPUTE(targets=all, filecheck-buffer=CHECK):-output-using-type
//TEST:SIMPLE(filecheck=SPV):-target spirv-asm -stage compute -entry computeMain

interface IBase
{
    func combine(other : This) -> This;
    [mutating]
    func combineInPlace(other : This)
    {
        this = combine(other);
    }
}

interface IDerived : IBase
{
}

struct Value : IDerived
{
    var value : int;
    init(value : int) { this.value = value; }
    func combine(other : This) -> This { return This(value + other.value); }
}

func combine<T : IBase>(left : T, right : T) -> T
{
    var left : T = left;
    left.combineInPlace(right);
    return left;
}

// SPV: OpEntryPoint
// HLSL: void {{.*}}computeMain

//TEST_INPUT: set resultBuffer = out ubuffer(data=[0 0 0 0], stride=4)
param resultBuffer : RWStructuredBuffer<int>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    var r : Value = combine<Value>(Value(20), Value(22));
    resultBuffer[0] = r.value;
    // CHECK: 42
}
