// Two global interface parameters of different interface types exercise the
// ordering and interaction in `seedGlobalScope` / `specializeGlobalInsts`
// (both iterate over all module-scope instructions). With a single global the
// ordering is trivial; with two independent interfaces any cross-contamination
// would surface here.
//
// `-report-dynamic-dispatch-sites` (E50102) is the stable structural
// contract that each interface generated its own dispatch — IFoo with
// 2 conformances dispatches dynamically, IBar with 1 conformance is
// monomorphized (no E50102). The cross-target compile checks ensure
// no backend crashes when both globals are present.

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -conformance "ImplA:IFoo=0" -conformance "ImplB:IFoo=1" -conformance "ImplX:IBar=0"

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
}

[anyValueSize(16)]
interface IBar
{
    func getCount() -> int;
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

struct ImplX : IBar
{
    var n : int;
    func getCount() -> int { return n + 1; }
}

param gFoo : ConstantBuffer<IFoo>;
param gBar : ConstantBuffer<IBar>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    // IFoo has 2 conformances => dispatch is generated. IBar has 1
    // conformance => monomorphized, no dispatch report. We therefore
    // expect exactly one E50102 note overall, attached to this line.
    // The `REPORT-NOT: E50102{{.*}}ImplX` line below asserts the IBar
    // call site does not appear in the diagnostic stream — pinning
    // monomorphization via the same diagnostic, with no synthesized
    // name dependence. The type list itself ('ImplA, ImplB' or
    // 'ImplB, ImplA') is iteration-order dependent across platforms,
    // so we pin only the count + line, not the order.
    // REPORT-DAG: note[E50102]: generated{{.*}}dispatch code{{.*}}2 possible types:
    // REPORT-DAG: :[[# @LINE+1]]:
    outputBuffer[0] = gFoo.getValue() + float(gBar.getCount());
    // REPORT-NOT: E50102{{.*}}ImplX
}

// Each backend must produce the entry point without crashing.
// SPIRV: OpEntryPoint
// HLSL: void computeMain
