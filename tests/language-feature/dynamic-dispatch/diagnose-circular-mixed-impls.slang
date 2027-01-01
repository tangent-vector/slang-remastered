// Mixed cyclic and non-cyclic implementations for the same interface.
//
// When an interface has both a non-cyclic implementation (GoodImpl) and a
// cyclic one (BadImpl), only the cyclic implementation should get E41003.
// Size inference should still work using the non-cyclic implementation.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv
//TEST:SIMPLE(filecheck=NEG,exit-code=2): -target spirv

[anyValueSize(32)]
interface IValue
{
    func get() -> float;
}

struct GoodImpl : IValue
{
    var data : float;
    func get() -> float { return data; }
}

// CHECK: error[E41003]
// CHECK: BadImpl
// CHECK: circular reference through interface
// CHECK: IValue
struct BadImpl : IValue
{
    var child : IValue;
    func get() -> float { return 0; }
}

func createGood() -> IValue
{
    var g : GoodImpl;
    g.data = 42.0;
    return g;
}

func createBad() -> IValue
{
    var b : BadImpl;
    return b;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var v : IValue = createGood();
    var w : IValue = createBad();
    // NEG-NOT: GoodImpl{{.*}}circular
    outputBuffer[0] = v.get() + w.get();
}
