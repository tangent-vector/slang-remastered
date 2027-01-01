// Regression for #11289: `lowerReinterpret` can see a vector whose length is
// still a generic value parameter when generic methods are retained through
// witness-table/dynamic-dispatch paths. The compiler must treat that layout
// size as unresolved instead of dereferencing the non-literal count as an
// integer.

//TEST:SIMPLE(filecheck=CHECK_SPIRV): -target spirv-asm -entry computeMain -stage compute -conformance "Impl:IReinterpreter=1"

param outputBuffer : RWStructuredBuffer<float>;

[anyValueSize(16)]
interface IReinterpreter
{
    func run<let N : int>(value : vector<float, N>) -> float;
}

struct Impl : IReinterpreter
{
    var scale : float;

    func run<let N : int>(value : vector<float, N>) -> float
    {
        return reinterpret<vector<float, N>>(value)[0] * scale;
    }
}

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain()
{
    var impl : Impl;
    impl.scale = 1.0;

    var obj : IReinterpreter = createDynamicObject<IReinterpreter, Impl>(1, impl);
    outputBuffer[0] = obj.run(float2(1.0, 2.0));
}

// CHECK_HLSL: RWStructuredBuffer<float > outputBuffer
// CHECK_HLSL: float Impl_run
// CHECK_HLSL: value_{{[0-9]+}}[int(0)] * {{.*}}scale_
// CHECK_HLSL-NOT: error

// CHECK_DXIL: define void @computeMain()
// CHECK_DXIL: float 1.000000e+00
// CHECK_DXIL-NOT: error

// CHECK_SPIRV: OpEntryPoint GLCompute %computeMain
// CHECK_SPIRV-NOT: error

// CHECK_CUDA: struct Impl
// CHECK_CUDA: Impl_run
// CHECK_CUDA: value_{{[0-9]+}}{{.*}} * {{.*}}scale_
// CHECK_CUDA-NOT: error
