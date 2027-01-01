// Entry point parameters can be interface-typed when type conformances are
// registered. The compiler generates dynamic dispatch code for method calls
// on these parameters, packing them as existential tuples in a constant buffer.
// Multiple interface-typed parameters are supported at the same entry point.

//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -stage compute -entry computeMain -conformance "ImplA:IFoo=0" -conformance "ImplB:IFoo=1" -conformance "BarImplA:IBar=0" -conformance "BarImplB:IBar=1"
// CUDA compute doesn't run collectEntryPointUniformParams, so interface-typed
// entry-point params emit E50104 instead of compiling.

[anyValueSize(16)]
interface IFoo
{
    func getValue() -> float;
}

[anyValueSize(16)]
interface IBar
{
    func weight() -> float;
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

struct BarImplA : IBar
{
    var w : float;
    func weight() -> float { return w; }
}

struct BarImplB : IBar
{
    var w : float;
    func weight() -> float { return w * 0.5; }
}

param outputBuffer : RWStructuredBuffer<float>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain(@Uniform foo : IFoo, @Uniform bar : IBar)
{
    // REPORT-DAG: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: :[[# @LINE+1]]:
    outputBuffer[0] = foo.getValue();
    // REPORT-DAG: generated {{.*}} dispatch code{{.*}} 2 possible types:
    // REPORT-DAG: :[[# @LINE+1]]:
    outputBuffer[1] = bar.weight();
}

// SPIRV: OpEntryPoint
// HLSL: void computeMain
// GLSL: void main()
// CUDA_ERR: error[E50104]
// MTL: void computeMain
// WGSL: fn computeMain
