//TEST:SIMPLE(filecheck=SPIRV): -target spirv-asm -entry main -stage compute

// Regression test for https://github.com/shader-slang/slang/issues/10520
//
// When a ConstantBuffer<T> is a field inside a struct wrapped by ParameterBlock,
// the ConstantBuffer must still receive Binding and DescriptorSet decorations.
// ConstantBuffer<uint> (scalar element) exercises the new non-Uniform size
// check. ConstantBuffer<MyData> (struct element) serves as a non-regression
// check for the existing struct-exclusion path.

struct MyData {
    var value : float4;
    var count : uint;
}

struct Resources {
    var constantBuf : ConstantBuffer<uint>;
    var structBuf : ConstantBuffer<MyData>;
    var writeBuf : RWStructuredBuffer<uint>;
}

param resources : ParameterBlock<Resources>;

// SPIRV-DAG: OpDecorate %resources_constantBuf{{.*}} Binding 0
// SPIRV-DAG: OpDecorate %resources_constantBuf{{.*}} DescriptorSet 0
// SPIRV-DAG: OpDecorate %resources_structBuf{{.*}} Binding 1
// SPIRV-DAG: OpDecorate %resources_structBuf{{.*}} DescriptorSet 0
// SPIRV-DAG: OpDecorate %resources_writeBuf{{.*}} Binding 2
// SPIRV-DAG: OpDecorate %resources_writeBuf{{.*}} DescriptorSet 0

// WGSL-DAG: @binding(0) @group(0) var<uniform> resources_constantBuf
// WGSL-DAG: @binding(1) @group(0) var<uniform> resources_structBuf
// WGSL-DAG: @binding(2) @group(0) var<storage, read_write> resources_writeBuf

// HLSL-DAG: resources_constantBuf{{.*}}register(b0)
// HLSL-DAG: resources_structBuf{{.*}}register(b1)
// HLSL-DAG: resources_writeBuf{{.*}}register(u0)

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point main() {
    resources.writeBuf[0] = resources.constantBuf + resources.structBuf.count;
}
