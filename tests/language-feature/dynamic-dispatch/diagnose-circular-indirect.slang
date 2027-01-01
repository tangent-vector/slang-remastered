// Indirect circular dependencies through multiple interfaces are also invalid.
//
// The circularity check must trace through all conforming types. If interface A
// has a conforming type that contains interface B, and interface B has a
// conforming type that contains interface A, this creates a cycle that prevents
// either from having a finite packed size.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv
//TEST:SIMPLE(filecheck=NEG,exit-code=2): -target spirv

[anyValueSize(32)]
interface IFoo
{
    func getValue() -> float;
}

[anyValueSize(32)]
interface IBar
{
    func process() -> float;
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: BarImpl
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IBar
struct BarImpl : IBar
{
    var foo : IFoo;
    func process() -> float { return foo.getValue(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: FooImpl
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IFoo
struct FooImpl : IFoo
{
    var bar : IBar;
    func getValue() -> float { return bar.process(); }
}

func createFoo() -> IFoo
{
    var f : FooImpl;
    return f;
}

func createBar() -> IBar
{
    var b : BarImpl;
    return b;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var f : IFoo = createFoo();
    var b : IBar = createBar();
    // NEG-NOT: error[E41011]
    outputBuffer[0] = f.getValue() + b.process();
}
