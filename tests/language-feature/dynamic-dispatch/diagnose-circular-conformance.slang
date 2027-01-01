// Direct circular dependency: struct contains the interface it implements.
//
// Dynamic dispatch uses a tagged union (AnyValue) to store conforming types at
// runtime. If a conforming type contains a field of the interface type it
// implements, the struct must be larger than the AnyValue it contains, but the
// AnyValue must be large enough to hold the struct. This is inherently
// unsatisfiable.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv
//TEST:SIMPLE(filecheck=CHECK_NEG,exit-code=2): -target spirv

[anyValueSize(32)]
interface IValue
{
    func get() -> float;
}

// CHECK: error[E41003]
// CHECK: BadImpl
// CHECK: circular reference through interface
// CHECK: IValue
// CHECK_NEG-NOT: error[E41011]
struct BadImpl : IValue
{
    var child : IValue;
    func get() -> float { return 0; }
}

func createValue() -> IValue
{
    var b : BadImpl;
    return b;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var v : IValue = createValue();
    outputBuffer[0] = v.get();
}
