// Test: Nested ParameterBlock containing bindless resource handles
// GitHub issue #8952: https://github.com/shader-slang/slang/issues/8952
//
// When ParameterBlocks are nested, each must be in its own descriptor set,
// and the bindless resource heap must be in a separate descriptor set from all of them
// to avoid descriptor type conflicts.
//

//TEST:SIMPLE(filecheck=CHECK): -target spirv-asm

// Struct containing only resource handles (no uniform data)
struct Texture2DHandleBuffer
{
    var texture2DbufferOfHandles : StructuredBuffer<Texture2D.Handle>;
}

// Nested ParameterBlock structure
struct NestedParameterBlock
{
    var BLOCK : ParameterBlock<Texture2DHandleBuffer>;
    var BLOCK2 : ParameterBlock<Texture2DHandleBuffer>;
}

param BLOCK_nested : ParameterBlock<NestedParameterBlock>;

param output : RWStructuredBuffer<float4>;

[shader("compute")]
[numthreads(1, 1, 1)]
entry_point computeMain([SystemValue("DispatchThreadID")] tid : uint3)
{
    // Access through the nested ParameterBlock
    var tex_nested : Texture2D = BLOCK_nested.BLOCK.texture2DbufferOfHandles[0];
    var tex_nested2 : Texture2D = BLOCK_nested.BLOCK2.texture2DbufferOfHandles[0];

    output[0] = tex_nested.Load(int3(0, 0, 0));
    output[1] = tex_nested2.Load(int3(0, 0, 0));
}

// Verify that the nested ParameterBlock's resource is in Set 1
// CHECK-DAG: OpDecorate %BLOCK_nested_BLOCK_texture2DbufferOfHandles{{.*}}DescriptorSet 1

// Verify that the nested ParameterBlock's resource is in Set 2
// CHECK-DAG: OpDecorate %BLOCK_nested_BLOCK2_texture2DbufferOfHandles{{.*}}DescriptorSet 2

// Verify that the resource heap is in Set 3 (NOT Set 1 or Set 2)
// CHECK-DAG: OpDecorate %__slang_resource_heap{{.*}}DescriptorSet 3

