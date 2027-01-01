// Verify that -report-dynamic-dispatch-sites correctly identifies
// dispatch sites when dynamic dispatch occurs through buffer element
// access (StructuredBuffer<IFoo> and RWStructuredBuffer<IFoo>).

//TEST:SIMPLE(filecheck=REPORT):-target spirv -stage compute -entry computeMain -report-dynamic-dispatch-sites -conformance "ImplA:IFoo=1" -conformance "ImplB:IFoo=2"

[anyValueSize(8)]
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

param inputBuffer : StructuredBuffer<IFoo>;
param rwBuffer : RWStructuredBuffer<IFoo>;
param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var val : IFoo = inputBuffer[0];
    // REPORT-DAG: generated {{.*}} dispatch code{{.*}} 2 possible types
    outputBuffer[0] = val.getValue();

    var rwVal : IFoo = rwBuffer[0];
    // REPORT-DAG: generated {{.*}} dispatch code{{.*}} 2 possible types
    outputBuffer[1] = rwVal.getValue();
}
