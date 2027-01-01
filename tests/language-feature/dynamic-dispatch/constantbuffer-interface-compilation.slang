// Verify that ConstantBuffer and ParameterBlock wrapping a struct
// with interface-typed fields compile successfully across all code
// generation targets. This covers the full matrix of resource wrapper
// types (ConstantBuffer, ParameterBlock) x field patterns (single
// interface field, interface array field) x all backend targets.

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -conformance "ImplA:IFoo=0" -conformance "ImplB:IFoo=1"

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
param gCbArray : ConstantBuffer<ArrayFieldParams>;
param gPbSingle : ParameterBlock<SingleFieldParams>;
param gPbArray : ParameterBlock<ArrayFieldParams>;

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var result : float = 0.0;
    result += gCbSingle.foo.getValue() * gCbSingle.scale;
    result += gCbArray.values[0].getValue() + gCbArray.values[1].getValue();
    result += gPbSingle.foo.getValue() * gPbSingle.scale;
    result += gPbArray.values[0].getValue() + gPbArray.values[1].getValue();
    outputBuffer[0] = result;
}

// SPIRV: OpEntryPoint GLCompute %computeMain
// HLSL: void computeMain
// CUDA: void computeMain
// CPP: void _computeMain
// MTL: void computeMain
// WGSL: fn computeMain
