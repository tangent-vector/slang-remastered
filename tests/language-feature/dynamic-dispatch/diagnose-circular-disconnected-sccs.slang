// Interfaces in different dependency cycles must not contaminate one another.
//
// If IA/IB form one cycle and IC/ID form another, an IA implementation that
// merely stores IC does not create a cycle back to IA and must not be diagnosed.

//TEST:SIMPLE(filecheck=CHECK,exit-code=2): -target spirv
//TEST:SIMPLE(filecheck=CHECK_NEG,exit-code=2): -target spirv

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

[anyValueSize(32)]
interface ID
{
    func d() -> float;
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: AToB
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IA
struct AToB : IA
{
    var bVal : IB;
    func a() -> float { return bVal.b(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: BToA
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IB
struct BToA : IB
{
    var aVal : IA;
    func b() -> float { return aVal.a(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: CToD
// CHECK-DAG: circular reference through interface
// CHECK-DAG: IC
struct CToD : IC
{
    var dVal : ID;
    func c() -> float { return dVal.d(); }
}

// CHECK-DAG: error[E41003]
// CHECK-DAG: DToC
// CHECK-DAG: circular reference through interface
// CHECK-DAG: ID
struct DToC : ID
{
    var cVal : IC;
    func d() -> float { return cVal.c(); }
}

// This depends on IC, which is cyclic elsewhere, but IC does not reach back to
// IA. The implementation is not itself circular and must not get E41003 merely
// because IC is cyclic in a different SCC.
// CHECK_NEG-NOT: type 'AUsesC' contains circular reference through interface 'IA'
struct AUsesC : IA
{
    var cVal : IC;
    func a() -> float { return cVal.c(); }
}

func makeA() -> IA
{
    var x : AToB;
    return x;
}

func makeB() -> IB
{
    var x : BToA;
    return x;
}

func makeC() -> IC
{
    var x : CToD;
    return x;
}

func makeD() -> ID
{
    var x : DToC;
    return x;
}

func makeAUsingC() -> IA
{
    var x : AUsesC;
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
    var d : ID = makeD();
    var aFromC : IA = makeAUsingC();
    outputBuffer[0] = a.a() + b.b() + c.c() + d.d() + aFromC.a();
}
