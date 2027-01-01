// Verify that -report-dynamic-dispatch-sites correctly identifies
// dispatch sites in ConstantBuffer and ParameterBlock with interface-
// typed struct fields. Each method call on an interface-typed field
// should generate a dispatch report noting the possible concrete types.

//TEST:SIMPLE(filecheck=REPORT):-target spirv -stage compute -entry computeMain -conformance "ImplA:IFoo=0" -conformance "ImplB:IFoo=1" -report-dynamic-dispatch-sites

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
}

struct ImplA : IFoo
{
    var v : float;
    func getValue() -> float { return v; }
}

struct ImplB : IFoo
{
    var v : float;
    func getValue() -> float { return v * 2.0; }
}

struct SingleFieldParams
{
    var foo : IFoo;
    var scale : float;
}

struct ArrayFieldParams
{
    var values : IFoo[2];
}

param gCbSingle : ConstantBuffer<SingleFieldParams>;
param gPbArray : ParameterBlock<ArrayFieldParams>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE+1]]:
    var a : float = gCbSingle.foo.getValue();

    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE+1]]:
    var b : float = gPbArray.values[0].getValue();

    // REPORT-DAG: note[E50102]: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: {{.*}}:[[# @LINE+1]]:
    var c : float = gPbArray.values[1].getValue();

    outputBuffer[0] = a * gCbSingle.scale + b + c;
}
