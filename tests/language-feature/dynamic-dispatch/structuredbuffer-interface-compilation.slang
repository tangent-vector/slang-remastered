// Verify that StructuredBuffer<IFoo> and RWStructuredBuffer<IFoo> compile
// successfully across all target backends.

//TEST:SIMPLE(filecheck=SPIRV):-target spirv-asm -stage compute -entry computeMain -conformance "ImplA:IFoo=1" -conformance "ImplB:IFoo=2"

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
    var readVal : IFoo = inputBuffer[0];
    outputBuffer[0] = readVal.getValue();

    var rwVal : IFoo = rwBuffer[0];
    outputBuffer[1] = rwVal.getValue();

    var a : ImplA;
    a.v = 1.0;
    rwBuffer[0] = a;
}

// SPIRV: OpEntryPoint GLCompute
// HLSL: void computeMain
// CUDA: void computeMain
// MTL: void computeMain
// WGSL: fn computeMain
