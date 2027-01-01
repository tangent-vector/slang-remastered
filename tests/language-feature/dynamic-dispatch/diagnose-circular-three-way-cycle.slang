// Three-interface dependency cycle: IA → IB → IC → IA.
//
// This exercises the cross-interface cycle detection with a cycle length > 2,
// validating that hasDependencyPath correctly traces through multiple hops.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv
//TEST:SIMPLE(filecheck=NEG,exit-code=2): -target spirv

[anyValueSize(32)]
interface IA
{
    func a() -> float;
}

[anyValueSize(32)]
interface IB
{
    func b() -> float;
}

[anyValueSize(32)]
interface IC
{
    func c() -> float;
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: AImpl
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IA
struct AImpl : IA
{
    var bField : IB;
    func a() -> float { return bField.b(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: BImpl
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IB
struct BImpl : IB
{
    var cField : IC;
    func b() -> float { return cField.c(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: CImpl
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IC
struct CImpl : IC
{
    var aField : IA;
    func c() -> float { return aField.a(); }
}

func makeA() -> IA
{
    var x : AImpl;
    return x;
}

func makeB() -> IB
{
    var x : BImpl;
    return x;
}

func makeC() -> IC
{
    var x : CImpl;
    return x;
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var a : IA = makeA();
    var b : IB = makeB();
    var c : IC = makeC();
    // NEG-NOT: error[E41011]
    outputBuffer[0] = a.a() + b.b() + c.c();
}
